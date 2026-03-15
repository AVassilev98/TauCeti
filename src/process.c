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
                                (PageSettings){.read = true, .execute = true, .user = true},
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

PageTable *prepareProcessPageTable(ProcessMemRangeInfo *processMemoryRanges)
{
    PageTable *pt = (PageTable *)vaddr(pAllocFrame());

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
    pAllocMemDescriptor(&fileMemDesc);
    loff_t fileOffset = 0;
    file.ops->read(&file, (char *)fileMemDesc.virtualAddr, fileSize, &fileOffset);

    uint8_t *fileData = (uint8_t *)fileMemDesc.virtualAddr;
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)fileData;

    // Validate ELF header
    CHECK_OR_RETURN_VAL(ehdr->e_magic == ELF_MAGIC, STATUS_INVALID_ARG,
        "Not an ELF file: %s\n", path);
    CHECK_OR_RETURN_VAL(ehdr->e_class == ELFCLASS32, STATUS_INVALID_ARG,
        "Not a 32-bit ELF: %s\n", path);
    CHECK_OR_RETURN_VAL(ehdr->e_data == ELFDATA2LSB, STATUS_INVALID_ARG,
        "Not little-endian ELF: %s\n", path);
    CHECK_OR_RETURN_VAL(ehdr->e_machine == EM_RISCV, STATUS_INVALID_ARG,
        "Not a RISC-V ELF: %s\n", path);

    uintptr_t entryPoint = ehdr->e_entry;
    Elf32_Phdr *phdrs = (Elf32_Phdr *)(fileData + ehdr->e_phoff);
    ProcessMemRangeInfo memRangeInfo = {};

    // Load PT_LOAD segments
    for (uint16_t i = 0; i < ehdr->e_phnum; i++)
    {
        Elf32_Phdr *phdr = &phdrs[i];
        if (phdr->p_type != PT_LOAD)
            continue;

        // Allocate pages for this segment
        MemoryDescriptor segDesc = {
            .alignment = PAGE_SZ,
            .size = PAGE_RND_UP(phdr->p_memsz),
        };
        pAllocMemDescriptor(&segDesc);

        // Copy file data into the allocated pages
        FCL_memcpy((void *)segDesc.virtualAddr, fileData + phdr->p_offset, phdr->p_filesz);

        // Zero out BSS portion (memsz > filesz)
        if (phdr->p_memsz > phdr->p_filesz)
        {
            FCL_memset((void *)(segDesc.virtualAddr + phdr->p_filesz), 0,
                       phdr->p_memsz - phdr->p_filesz);
        }

        // Determine which range this segment maps to based on flags
        if (phdr->p_flags & PF_X)
        {
            memRangeInfo.textRange = (ProcessMemRange){
                .startAddress = phdr->p_vaddr,
                .physicalAddress = segDesc.physicalAddr,
                .numPages = PAGE_RND_UP(phdr->p_memsz) / PAGE_SZ,
            };
        }
        else if (phdr->p_flags & PF_W)
        {
            memRangeInfo.dataRange = (ProcessMemRange){
                .startAddress = phdr->p_vaddr,
                .physicalAddress = segDesc.physicalAddr,
                .numPages = PAGE_RND_UP(phdr->p_memsz) / PAGE_SZ,
            };
        }
        else
        {
            memRangeInfo.roDataRange = (ProcessMemRange){
                .startAddress = phdr->p_vaddr,
                .physicalAddress = segDesc.physicalAddr,
                .numPages = PAGE_RND_UP(phdr->p_memsz) / PAGE_SZ,
            };
        }
    }

    // Free the file buffer
    pFreeMemDescriptor(&fileMemDesc);

    ProcessInfo *createdProcess = createProcess(&memRangeInfo, entryPoint);
    CHECK_OR_RETURN_VAL(createdProcess != NULL, STATUS_INVALID_ARG, "Failed to create process from ELF %s", path);

    FCL_memcpy(outProc, createdProcess, sizeof(ProcessInfo));
    return STATUS_OK;
}

void destroyProcess(ProcessInfo *process);