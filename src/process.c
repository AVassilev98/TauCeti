#include "process.h"
#include "kalloc.h"
#include "mmu.h"
#include "utils.h"
#include "exceptions.h"
#include "vfs.h"
#include "elf.h"

#define PROCESS_START_PC 0x1000000
void dummyProcess()
{
    volatile int a = 0;
    while(1) 
    {
        a++;
    }
}

void mapTrapFrameIntoPageTable(PageTable *pt)
{
    pagesMapToAnyPagingOff(TRAP_FRAME_ADDRESS, PAGE_SZ, (PageSettings){.read = true, .write = true}, pt);
}

void mapProcessMemRangesIntoPageTable(FCL_ProcessMemRange_SList *processMemoryRanges, PageTable *pt)
{
    pagesMapToAnyPagingOff(VIRT_ALLOC_MEM_START_OFFSET - PROCESS_DEFAULT_STACK_SIZE,
                            PROCESS_DEFAULT_STACK_SIZE,
                            (PageSettings){.read = true, .write = true, .user = true},
                            pt);


    FCL_ProcessMemRange_SListIterator it = FCL_ProcessMemRange_slist_begin(processMemoryRanges);
    FCL_ProcessMemRange_SListIterator end = FCL_ProcessMemRange_slist_end(processMemoryRanges);
    while(!FCL_ProcessMemRange_slist_iterator_eq(it, end))
    {
        ProcessMemRange *segment = &it.ptr->data;
        pagesMapToAddrPagingOff(segment->startAddress, segment->numPages * PAGE_SZ, segment->physicalAddress, segment->memoryRangeSettings, pt);
        it = FCL_ProcessMemRange_slist_iterator_next(it);
    }
}

PageTable *prepareProcessPageTable(FCL_ProcessMemRange_SList *processMemoryRanges)
{
    PageTable *pt = (PageTable *)vaddr(pAllocFrame());
    FCL_memset(pt->ptes, 0, sizeof(pt->ptes));

    mapKernelIntoPageTable(pt);
    mapTrapFrameIntoPageTable(pt);
    mapProcessMemRangesIntoPageTable(processMemoryRanges, pt);
    return pt;
}

TCStatus initializeTrapFrame(ProcessInfo *process)
{
    process->trapFrame = (TrapFrame *)TRAP_FRAME_ADDRESS;
    process->trapFrame->a0 = 0;
    pagesMapToAnyPagingOff(KERNEL_STACK_ADDRESS_LO,
                            PROCESS_DEFAULT_STACK_SIZE,
                            (PageSettings){.read = true, .write = true, .user = false},
                            process->pageTable);
    process->trapFrame->kernelStack = (PAGE *)(KERNEL_STACK_ADDRESS_HI);
    process->trapFrame->syscall = handle_exception;
    process->trapFrame->sepcAddress = process->entryPoint;
    process->trapFrame->process = process;
    // TODO: Choose a better ra
    process->trapFrame->ra = 0;
    process->trapFrame->fp = VIRT_ALLOC_MEM_START_OFFSET;
    process->trapFrame->sp = VIRT_ALLOC_MEM_START_OFFSET;

    return STATUS_OK;
}

ProcessInfo *createProcess(FCL_ProcessMemRange_SList *processMemoryRanges, uintptr_t entryPoint)
{
    ProcessInfo *process = vmalloc(sizeof(ProcessInfo));
    PageTable *pageTable = prepareProcessPageTable(processMemoryRanges);
    static uint64_t pidCounter = 1;

    *process = (ProcessInfo){
        .priority = PROCESS_PRIORITY_NORMAL,
        .runState = PROCESS_STATE_READY,
        .pid = pidCounter++,
        .entryPoint = entryPoint,
        .pageTable = pageTable,
        .memRanges = processMemoryRanges
    };
    swapPageTable(pageTable);
    
    initializeTrapFrame(process);
    return process;
}

TCStatus tryCreateProcessFromELF(char *path, ProcessInfo *outProc)
{
    VFSPath vfsPath;
    VFSFile file = {};
    CHECK_OK_OR_RETURN(vfsPathLookup(path, 0, &vfsPath),
        "Did not find path;\n");
    CHECK_OK_OR_RETURN(vfsFileOpen(&file, vfsPath.dentry, 0),
        "Failed to open file;\n");

    // Read the entire file into a kernel buffer
    size_t fileSize = vfsPath.dentry->inode->size;
    MemoryDescriptor fileMemDesc = {
        .alignment = PAGE_SZ,
        .size = fileSize,
    };
    CHECK_OK_OR_RETURN(pAllocMemDescriptor(&fileMemDesc), "Failed to allocate file buffer for ELF\n");
    loff_t fileOffset = 0;
    file.ops->read(&file, (char *)fileMemDesc.virtualAddr, fileSize, &fileOffset);

    uint8_t *fileData = (uint8_t *)fileMemDesc.virtualAddr;
    Elf32_Ehdr *ehdr32 = (Elf32_Ehdr *)fileData;

    // Validate ELF header (class-agnostic fields are at the same offsets)
    CHECK_OR_RETURN_VAL(ehdr32->e_magic == ELF_MAGIC, STATUS_INVALID_ARG,
        "Not an ELF file: %s\n", path);
    CHECK_OR_RETURN_VAL(ehdr32->e_class == ELFCLASS32 || ehdr32->e_class == ELFCLASS64,
        STATUS_INVALID_ARG, "Unknown ELF class: %s\n", path);
    CHECK_OR_RETURN_VAL(ehdr32->e_data == ELFDATA2LSB, STATUS_INVALID_ARG,
        "Not little-endian ELF: %s\n", path);
    CHECK_OR_RETURN_VAL(ehdr32->e_machine == EM_RISCV, STATUS_INVALID_ARG,
        "Not a RISC-V ELF: %s\n", path);

    uint8_t elfClass = ehdr32->e_class;
    uintptr_t entryPoint;
    uint16_t phnum;
    uint16_t phentsize;
    uintptr_t phoff;

    if (elfClass == ELFCLASS64)
    {
        Elf64_Ehdr *ehdr64 = (Elf64_Ehdr *)fileData;
        entryPoint = (uintptr_t)ehdr64->e_entry;
        phnum      = ehdr64->e_phnum;
        phentsize  = ehdr64->e_phentsize;
        phoff      = (uintptr_t)ehdr64->e_phoff;
    }
    else
    {
        entryPoint = (uintptr_t)ehdr32->e_entry;
        phnum      = ehdr32->e_phnum;
        phentsize  = ehdr32->e_phentsize;
        phoff      = (uintptr_t)ehdr32->e_phoff;
    }

    FCL_ProcessMemRange_SList *segmentList = vmalloc(sizeof(FCL_ProcessMemRange_SList));
    FCL_ProcessMemRange_slist_init(getGenericKernelAllocator() ,segmentList);

    // Load PT_LOAD segments
    for (uint16_t i = 0; i < phnum; i++)
    {
        uint32_t  p_type;
        uint32_t  p_flags;
        uintptr_t p_offset;
        uintptr_t p_vaddr;
        uintptr_t p_filesz;
        uintptr_t p_memsz;

        if (elfClass == ELFCLASS64)
        {
            Elf64_Phdr *ph = (Elf64_Phdr *)(fileData + phoff + i * phentsize);
            p_type   = ph->p_type;
            p_flags  = ph->p_flags;
            p_offset = (uintptr_t)ph->p_offset;
            p_vaddr  = (uintptr_t)ph->p_vaddr;
            p_filesz = (uintptr_t)ph->p_filesz;
            p_memsz  = (uintptr_t)ph->p_memsz;
        }
        else
        {
            Elf32_Phdr *ph = (Elf32_Phdr *)(fileData + phoff + i * phentsize);
            p_type   = ph->p_type;
            p_flags  = ph->p_flags;
            p_offset = (uintptr_t)ph->p_offset;
            p_vaddr  = (uintptr_t)ph->p_vaddr;
            p_filesz = (uintptr_t)ph->p_filesz;
            p_memsz  = (uintptr_t)ph->p_memsz;
        }

        if (p_type != PT_LOAD)
            continue;

        // Allocate pages for this segment
        MemoryDescriptor segDesc = {
            .alignment = PAGE_SZ,
            .size = PAGE_RND_UP(p_memsz),
        };
        CHECK_OK_OR_RETURN(pAllocMemDescriptor(&segDesc), "Failed to allocate pages for ELF segment\n");

        // Copy file data into the allocated pages
        FCL_memcpy((void *)segDesc.virtualAddr, fileData + p_offset, p_filesz);

        // Zero out BSS portion (memsz > filesz)
        if (p_memsz > p_filesz)
        {
            FCL_memset((void *)(segDesc.virtualAddr + p_filesz), 0, p_memsz - p_filesz);
        }

        // Determine which range this segment maps to based on flags.
        // A segment with PF_X goes to textRange; if it also has PF_W (e.g. a
        // single combined RWE segment), record that so we can map it writable.
        ProcessMemRange segRange = {
            .memoryRangeSettings   = {
                .execute    = (p_flags & PF_X),
                .write      = (p_flags & PF_W),
                .read       = true,
                .user       = true,
            },
            .startAddress    = p_vaddr,
            .physicalAddress = segDesc.physicalAddr,
            .numPages        = PAGE_RND_UP(p_memsz) / PAGE_SZ,
            .writable        = (p_flags & PF_W) != 0,
        };
        FCL_ProcessMemRange_SListNode *segmentNode = vmalloc(sizeof(FCL_ProcessMemRange_SListNode));
        FCL_ProcessMemRange_slist_node_init(segmentNode, &segRange);
        FCL_ProcessMemRange_slist_append_node(segmentList, segmentNode);
    }

    // Free the file buffer
    pFreeMemDescriptor(&fileMemDesc);

    ProcessInfo *createdProcess = createProcess(segmentList, entryPoint);
    CHECK_OR_RETURN_VAL(createdProcess != NULL, STATUS_INVALID_ARG, "Failed to create process from ELF %s", path);

    FCL_memcpy(outProc, createdProcess, sizeof(ProcessInfo));
    return STATUS_OK;
}

void destroyProcess(ProcessInfo *process);