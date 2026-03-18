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

void mapProcessMemRangesIntoPageTable(ProcessMemRangeInfo *processMemoryRanges, PageTable *pt)
{
    pagesMapToAnyPagingOff(VIRT_ALLOC_MEM_START_OFFSET - PROCESS_DEFAULT_STACK_SIZE,
                            PROCESS_DEFAULT_STACK_SIZE,
                            (PageSettings){.read = true, .write = true, .user = true},
                            pt);

    if (processMemoryRanges->textRange.numPages > 0)
    {
        pagesMapToAddrPagingOff(processMemoryRanges->textRange.startAddress,
                                processMemoryRanges->textRange.numPages * PAGE_SZ,
                                processMemoryRanges->textRange.physicalAddress,
                                (PageSettings){.read = true, .execute = true, .user = true,
                                               .write = processMemoryRanges->textRange.writable},
                                pt);
    }

    if (processMemoryRanges->dataRange.numPages > 0)
    {
        pagesMapToAddrPagingOff(processMemoryRanges->dataRange.startAddress,
                                processMemoryRanges->dataRange.numPages * PAGE_SZ,
                                processMemoryRanges->dataRange.physicalAddress,
                                (PageSettings){.read = true, .write = true, .user = true},
                                pt);
    }

    if (processMemoryRanges->roDataRange.numPages > 0)
    {
        pagesMapToAddrPagingOff(processMemoryRanges->roDataRange.startAddress,
                                processMemoryRanges->roDataRange.numPages * PAGE_SZ,
                                processMemoryRanges->roDataRange.physicalAddress,
                                (PageSettings){.read = true, .user = true},
                                pt);
    }

    processMemoryRanges->stackRange.startAddress = VIRT_ALLOC_MEM_START_OFFSET;
    processMemoryRanges->stackRange.numPages = (PROCESS_DEFAULT_STACK_SIZE / PAGE_SZ);
}

static uintptr_t s_fbPhysAddr = 0;
static size_t s_fbSize = 0;

void processSetFramebuffer(uintptr_t physAddr, size_t size)
{
    s_fbPhysAddr = physAddr;
    s_fbSize = size;
}

static void mapFramebufferIntoPageTable(PageTable *pt)
{
    if (s_fbPhysAddr != 0 && s_fbSize != 0)
    {
        pagesMapToAddrPagingOff(USER_FRAMEBUFFER_ADDRESS,
                                PAGE_RND_UP(s_fbSize),
                                s_fbPhysAddr,
                                (PageSettings){.read = true, .write = true, .user = true},
                                pt);
    }
}

PageTable *prepareProcessPageTable(ProcessMemRangeInfo *processMemoryRanges)
{
    PageTable *pt = (PageTable *)vaddr(pAllocFrame());
    FCL_memset(pt->ptes, 0, sizeof(pt->ptes));

    mapKernelIntoPageTable(pt);
    mapTrapFrameIntoPageTable(pt);
    mapProcessMemRangesIntoPageTable(processMemoryRanges, pt);
    mapFramebufferIntoPageTable(pt);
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
    // TODO: Choose a better ra
    process->trapFrame->ra = 0;
    process->trapFrame->fp = VIRT_ALLOC_MEM_START_OFFSET;
    process->trapFrame->sp = VIRT_ALLOC_MEM_START_OFFSET;

    return STATUS_OK;
}

ProcessInfo *createProcess(ProcessMemRangeInfo *processMemoryRanges, uintptr_t entryPoint)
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
    };
    FCL_memcpy(&process->memRanges, processMemoryRanges, sizeof(ProcessMemRangeInfo));
    swapPageTable(pageTable);
    
    initializeTrapFrame(process);
    return process;
}

TCStatus tryCreateProcessFromFlatBinary(char *path, ProcessInfo *outProc)
{
    VFSPath vfsPath;
    VFSFile file = {};
    CHECK_OK_OR_RETURN(vfsPathLookup(path, 0, &vfsPath),
        "Did not find path;\n");
    CHECK_OK_OR_RETURN(vfsFileOpen(&file, vfsPath.dentry, 0),
        "Failed to open file;\n");
    loff_t fileOffset = 0;
    
    MemoryDescriptor executableMemDescriptor = {
        .alignment = PAGE_SZ,
        .size = vfsPath.dentry->inode->size,
    };
    pAllocMemDescriptor(&executableMemDescriptor);
    file.ops->read(&file, (char *)executableMemDescriptor.virtualAddr, vfsPath.dentry->inode->size, &fileOffset);

    ProcessMemRangeInfo memRangeInfo = {
        .textRange = {
            .startAddress = PROCESS_START_PC,
            .physicalAddress = executableMemDescriptor.physicalAddr,
            .numPages = PAGE_RND_UP(vfsPath.dentry->inode->size) / PAGE_SZ,
        }
    };
    
    ProcessInfo *createdProcess = createProcess(&memRangeInfo, PROCESS_START_PC);
    CHECK_OR_RETURN_VAL(createdProcess != NULL, STATUS_INVALID_ARG, "Failed to create process from file %s", path);

    FCL_memcpy(outProc, createdProcess, sizeof(ProcessInfo));
    return STATUS_OK;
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

    ProcessMemRangeInfo memRangeInfo = {};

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
            .startAddress    = p_vaddr,
            .physicalAddress = segDesc.physicalAddr,
            .numPages        = PAGE_RND_UP(p_memsz) / PAGE_SZ,
            .writable        = (p_flags & PF_W) != 0,
        };
        if (p_flags & PF_X)
            memRangeInfo.textRange = segRange;
        else if (p_flags & PF_W)
            memRangeInfo.dataRange = segRange;
        else
            memRangeInfo.roDataRange = segRange;
    }

    // Free the file buffer
    pFreeMemDescriptor(&fileMemDesc);

    ProcessInfo *createdProcess = createProcess(&memRangeInfo, entryPoint);
    CHECK_OR_RETURN_VAL(createdProcess != NULL, STATUS_INVALID_ARG, "Failed to create process from ELF %s", path);

    FCL_memcpy(outProc, createdProcess, sizeof(ProcessInfo));
    return STATUS_OK;
}

void destroyProcess(ProcessInfo *process);