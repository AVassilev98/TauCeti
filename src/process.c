#include "process.h"
#include "kalloc.h"
#include "mmu.h"
#include "utils.h"
#include "exceptions.h"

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

    uint64_t dummyProcessPhysicalAddress = (uintptr_t)(dummyProcess) - getMMU()->kernelVirtualMemoryRange.offset + getMMU()->kernelPhysicalMemoryRange.offset;
    uint64_t dummyProcessPageAligned = PAGE_RND_DWN(dummyProcessPhysicalAddress);

    pagesMapToAddrPagingOff(PROCESS_START_PC,
                            PAGE_SZ,
                            dummyProcessPageAligned,
                            (PageSettings){.read = true, .execute = true, .user = true},
                            pt);

    processMemoryRanges->stackRange.startAddress = VIRT_ALLOC_MEM_START_OFFSET;
    processMemoryRanges->stackRange.numPages = (PROCESS_DEFAULT_STACK_SIZE / PAGE_SZ);
    processMemoryRanges->textRange.startAddress = PROCESS_START_PC + (dummyProcessPhysicalAddress - dummyProcessPageAligned);
    processMemoryRanges->textRange.numPages = 1;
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
    process->trapFrame->sepcAddress = process->memRanges->textRange.startAddress;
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
        .memRanges = processMemoryRanges,
    };
    swapPageTable(pageTable);
    
    initializeTrapFrame(process);
    return process;
}
void destroyProcess(ProcessInfo *process);