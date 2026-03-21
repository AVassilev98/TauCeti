#include "scheduler.h"
#include "process.h"
#include "printf.h"
#include "kalloc.h"
#include "riscv.h"
#include "regutils.h"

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
    s_scheduler.currentProcess = p;
    swapPageTable(p->pageTable);
    printf("== Scheduler == Switching to process id %d - returning to PC: 0x%llx\n", p->pid, p->trapFrame->sepcAddress);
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

ProcessInfo *schedulerGetCurrentProcess()
{
    return s_scheduler.currentProcess;
}

void schedulerTerminateCurrentProcess(void)
{
    // Null out the current process so schedule() won't push it back to the ready list
    s_scheduler.currentProcess = NULL;
}

static void wakeSleepingProcesses()
{
    uint64_t now = 0;
    GET_CSR_REG(TIME, now);

    size_t count = s_scheduler.readyList.size;
    for (size_t i = 0; i < count; i++)
    {
        ProcessInfo *p = NULL;
        FCL_P_ProcessInfo_ring_buffer_pop(&s_scheduler.readyList, &p);
        if (p->runState == PROCESS_STATE_SLEEPING && now >= p->wakeTime)
        {
            p->runState = PROCESS_STATE_READY;
        }
        FCL_P_ProcessInfo_ring_buffer_push(&s_scheduler.readyList, &p);
    }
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
        wakeSleepingProcesses();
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