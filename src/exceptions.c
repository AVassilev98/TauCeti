#include "exceptions.h"
#include "cpuinfo.h"
#include "mmu.h"
#include "stdint.h"
#include "riscv.h"
#include "regutils.h"
#include "stdbool.h"
#include "scheduler.h"
#include "syscall.h"
#include "kerneldef.h"

static const char *interrupt_translation_table[] = 
{
    [SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_USER]         = STRINGIFY(SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_USER),
    [SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_SUPERVISOR]   = STRINGIFY(SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_SUPERVISOR),
    [SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_USER]            = STRINGIFY(SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_USER),
    [SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_SUPERVISOR]      = STRINGIFY(SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_SUPERVISOR),
    [SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_USER]         = STRINGIFY(SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_USER),
    [SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_SUPERVISOR]   = STRINGIFY(SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_SUPERVISOR),
};

static const char *exception_translation_table[] = 
{
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_MISALIGNED]       = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_MISALIGNED),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ACCESS_FAULT]     = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ACCESS_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ILLEGAL]          = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ILLEGAL),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_BREAKPOINT]            = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_BREAKPOINT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_ACCESS_FAULT]     = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_ACCESS_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_MISALIGNED]        = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_MISALIGNED),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_ACCESS_FAULT]      = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_ACCESS_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_U_ENVIRONMENT_CALL]    = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_U_ENVIRONMENT_CALL),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_S_ENVIRONMENT_CALL]    = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_S_ENVIRONMENT_CALL),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_PAGE_FAULT]       = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_PAGE_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_PAGE_FAULT]       = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_PAGE_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_STORE_PAGE_FAULT]      = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_STORE_PAGE_FAULT),
};
 
static void _handleTimerInterrupt()
{
    static unsigned int count = 0;
    CPUInfo *cpuInfo = getCpuInfo();
    uint64_t time = 0;
    GET_CSR_REG(TIME, time);
    uint64_t secondsElapsed = time / cpuInfo->timebase;

    printf("%llu seconds elapsed since boot INTR #%d\n", secondsElapsed, count);
    SET_CSR_REG(SUPERVISOR_TIME_COMPARE, time + cpuInfo->timebase / 10);

    uint64_t sip_val = 0;
    GET_CSR_REG(SUPERVISOR_INTERRUPT_PENDING, sip_val);
    FIELD_SET_C(sip_val, SUPERVISOR_INTERRUPT_PENDING, _SUPERVISOR_TIMER, _EMPTY);
    SET_CSR_REG(SUPERVISOR_INTERRUPT_PENDING, sip_val);
}

void handle_exception()
{
    printf("Handling Interrupt...\n");

    uint64_t stcause_val = UINT64_MAX;
    uint64_t stval_val = UINT64_MAX;
    GET_CSR_REG(SUPERVISOR_CAUSE, stcause_val);
    GET_CSR_REG(SUPERVISOR_TRAP_VALUE, stval_val);

    bool is_interrupt = FIELD_GET(stcause_val, SUPERVISOR_CAUSE, _INTERRUPT_FLAG);
    if (is_interrupt)
    {
        uint64_t interrupt_code = FIELD_GET(stcause_val, SUPERVISOR_CAUSE, _INTERRUPT_CODE);
        printf("Received Interrupt %x - %s\n", interrupt_code, interrupt_translation_table[interrupt_code], stval_val);

        switch(interrupt_code)
        {
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_USER:
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_SOFTWARE_SUPERVISOR:
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_USER:
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_TIMER_SUPERVISOR:
                _handleTimerInterrupt();
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_USER:
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_SUPERVISOR:
                break;
            default:
                printf("Unrecognized Interrupt!\n");
        }

        schedule();
    }
    else
    {
        uint64_t exception_code = FIELD_GET(stcause_val, SUPERVISOR_CAUSE, _EXCEPTION_CODE);
        printf("Exception signal received: %x - %s: %p\n", exception_code, exception_translation_table[exception_code], stval_val);

        uint64_t sepc_val = 0;
        GET_CSR_REG(SUPERVISOR_EXCEPTION_PROGRAM_COUNTER, sepc_val);
        printf("  sepc: %p\n", sepc_val);

        switch(exception_code)
        {
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_MISALIGNED:
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ACCESS_FAULT:
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ILLEGAL:
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_BREAKPOINT: 
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_ACCESS_FAULT: 
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_MISALIGNED: 
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_ACCESS_FAULT: 
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_U_ENVIRONMENT_CALL:
            {
                TrapFrame *tf = (TrapFrame *)TRAP_FRAME_ADDRESS;
                tf->sepcAddress += 4; // advance past ecall
                tf->a0 = (uint64_t)handle_syscall(tf);
                break;
            }
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_S_ENVIRONMENT_CALL: 
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_PAGE_FAULT: 
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_PAGE_FAULT:
                break;
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_STORE_PAGE_FAULT: 
                break;
            default:
                printf("Unrecognized Exception!\n");
        }
        schedule();
    }
}
