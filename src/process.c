#include "process.h"
#include "kalloc.h"
#include "mmu.h"
#include "utils.h"
#include "exceptions.h"
#include "vfs.h"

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

    pagesMapToAddrPagingOff(processMemoryRanges->textRange.startAddress,
                            processMemoryRanges->textRange.numPages * PAGE_SZ,
                            processMemoryRanges->textRange.physicalAddress,
                            (PageSettings){.read = true, .execute = true, .user = true},
                            pt);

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
    process->trapFrame->sepcAddress = process->memRanges.textRange.startAddress;
    // TODO: Choose a better ra
    process->trapFrame->ra = 0;
    process->trapFrame->fp = VIRT_ALLOC_MEM_START_OFFSET;
    process->trapFrame->sp = VIRT_ALLOC_MEM_START_OFFSET;

    return STATUS_OK;
}

ProcessInfo *createProcess(ProcessMemRangeInfo *processMemoryRanges)
{
    ProcessInfo *process = vmalloc(sizeof(ProcessInfo));
    PageTable *pageTable = prepareProcessPageTable(processMemoryRanges);
    static uint64_t pidCounter = 1;

    *process = (ProcessInfo){
        .priority = PROCESS_PRIORITY_NORMAL,
        .runState = PROCESS_STATE_READY,
        .pid = pidCounter++,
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
    
    ProcessInfo *createdProcess = createProcess(&memRangeInfo);
    CHECK_OR_RETURN_VAL(createdProcess != NULL, STATUS_INVALID_ARG, "Failed to create process from file %s", path);
    
    FCL_memcpy(outProc, createdProcess, sizeof(ProcessInfo));
    return STATUS_OK;
};

void destroyProcess(ProcessInfo *process);