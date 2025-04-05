#include "scheduler.h"
#include "process.h"
#include "printf.h"
#include "kalloc.h"

#include "utils.h"
typedef struct ProcessInfo* P_ProcessInfo;
#define FCL_RING_BUFFER_TYPE P_ProcessInfo
#include "FCL_ring_buffer.h"

typedef struct Scheduler
{
    FCL_P_ProcessInfo_RingBuffer readyList;
    ProcessInfo *currentProcess;
} Scheduler;
Scheduler s_scheduler;

extern void user_restore(void);
static void switchToProcess(ProcessInfo *p)
{
    printf("== Scheduler == Switching to process id %d - returning to PC: 0x%llx\n", p->pid, p->trapFrame->sepcAddress);
    s_scheduler.currentProcess = p;
    swapPageTable(p->pageTable);
    user_restore();
}

void initScheduler()
{
    s_scheduler.currentProcess = NULL;
    FCL_P_ProcessInfo_ring_buffer_init(getGenericKernelAllocator(), &s_scheduler.readyList, 8);
}

void schedulerAddProcess(ProcessInfo *process)
{
    FCL_P_ProcessInfo_ring_buffer_push(&s_scheduler.readyList, &process);
}

void schedule()
{
    ProcessInfo *process = NULL;
    if (s_scheduler.currentProcess != NULL)
    {
        FCL_P_ProcessInfo_ring_buffer_push(&s_scheduler.readyList, &s_scheduler.currentProcess);
    }
    while (s_scheduler.readyList.size != 0)
    {
        FCL_P_ProcessInfo_ring_buffer_pop(&s_scheduler.readyList, &process);
        if (process->runState == PROCESS_STATE_READY)
        {
            switchToProcess(process);
        }
        else
        {
            FCL_P_ProcessInfo_ring_buffer_push(&s_scheduler.readyList, &process);
        }
    }

    printf("Ran out of tasks to run! Aborting!\n");
    asm volatile("wfi");
}