#include "exceptions.h"
#include "stdint.h"
#include "riscv.h"
#include "regutils.h"
#include "stdbool.h"
#include "utils.h"
#include "printf.h"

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
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_MISALIGNED]   = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_MISALIGNED),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ACCESS_FAULT] = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ACCESS_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ILLEGAL]      = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_ILLEGAL),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_BREAKPOINT]        = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_BREAKPOINT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_ACCESS_FAULT] = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_ACCESS_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_MISALIGNED]    = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_MISALIGNED),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_ACCESS_FAULT]  = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_AMO_ACCESS_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_ENVIRONMENT_CALL]  = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_ENVIRONMENT_CALL),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_PAGE_FAULT]   = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_INST_PAGE_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_PAGE_FAULT]   = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_LOAD_PAGE_FAULT),
    [SUPERVISOR_CAUSE_EXCEPTION_CODE_STORE_PAGE_FAULT]  = STRINGIFY(SUPERVISOR_CAUSE_EXCEPTION_CODE_STORE_PAGE_FAULT),
};
 
 __attribute__((__aligned__(4))) void exception_handler()
{
    static const uint64_t offset = KERNEL_VIRT_BASE_OFFSET;
    asm volatile("add sp, sp, %0"
    :                                       
    : "r"(offset));
    asm volatile("add fp, fp, %0"
    :                                       
    : "r"(offset));
    printf("Entering exception handler\n");

    uint64_t stcause_val = UINT64_MAX;
    uint64_t stval_val = UINT64_MAX;
    GET_CSR_REG(MACHINE_CAUSE, stcause_val);
    GET_CSR_REG(mtval, stval_val);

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
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_USER:
                break;
            case SUPERVISOR_CAUSE_INTERRUPT_CODE_EXTERNAL_SUPERVISOR:
                break;
            default:
                printf("Unrecognized Interrupt!\n");
        }
    }
    else
    {
        uint64_t exception_code = FIELD_GET(stcause_val, SUPERVISOR_CAUSE, _EXCEPTION_CODE);
        printf("Exception signal received: %x - %s: %p\n", exception_code, exception_translation_table[exception_code], stval_val);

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
            case SUPERVISOR_CAUSE_EXCEPTION_CODE_ENVIRONMENT_CALL: 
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
    }

    asm volatile("wfi");
}