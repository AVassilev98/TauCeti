#include "stddef.h"
#include "stdarg.h"
#include "stdbool.h"

#include "utils.h"
#include "kerneldef.h"
#include "regutils.h"
#include "riscv.h"

uint8_t getHartID()
{
    uint8_t hartId = UINT8_MAX;
    GET_CSR_REG(MACHINE_HART_ID, hartId);
    return hartId;
}

void uartPutChar(char c)
{
    volatile char *uart_ptr = (char *)UART_ADDRESS;
    *uart_ptr = c;
}

static const char digits[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
static void uartPutUint32(uint32_t val, uint8_t base)
{
    if (base < 2 || base > 16)
    {
        return;
    }
    if (val == 0)
    {
        uartPutChar('0');
        return;
    }

    char scratch[32] = {};
    int i = 0;
    for (i = 0; val != 0; val /= base, i++)
    {
        scratch[i] = digits[val % base];
    }
    for (; i > 0; i--)
    {
        uartPutChar(scratch[i - 1]);
    }
}

static void uartPutUint64(uint64_t val, uint8_t base)
{
    if (base < 2 || base > 16)
    {
        return;
    }
    if (val == 0)
    {
        uartPutChar('0');
        return;
    }

    char scratch[32] = {};
    int i = 0;
    for (i = 0; val != 0; val /= base, i++)
    {
        scratch[i] = digits[val % base];
    }
    for (; i > 0; i--)
    {
        uartPutChar(scratch[i - 1]);
    }
}

static void uartPutInt(int32_t val, uint8_t base)
{
    if (base < 2 || base > 16)
    {
        return;
    }
    if (val == 0)
    {
        uartPutChar('0');
        return;
    }
    if (val < 0)
    {
        uartPutChar('-');
    }

    char scratch[32] = {};
    int i = 0;
    for (i = 0; val != 0; val /= base, i++)
    {
        scratch[i] = digits[val % base];
    }
    for (; i > 0; i--)
    {
        uartPutChar(scratch[i - 1]);
    }
}

void print(char *line)
{
    if (line == NULL)
    {
        return;
    }
    while (*line != '\0')
    {
        uartPutChar(*line);
        line++; 
    }
}

void printf(char *line, ...)
{
    va_list args;
    char c = '\0';

    va_start(args, line);
    for (int i = 0; (c = line[i]) != '\0'; i++)
    {
        if (c != '%')
        {
            uartPutChar(c);
            continue;
        }
        c = line[++i];
        switch(c)
        {
            case 'u':
                uartPutUint32(va_arg(args, uint32_t), 10);
                break;
            case 'd':
                uartPutInt(va_arg(args, int32_t), 10);
                break;
            case 'x':
                uartPutUint32(va_arg(args, uint32_t), 16);
                break;
            case 'p':
                uartPutUint64(va_arg(args, uint64_t), 16);
                break;
            case '%':
                uartPutChar('%');
                break;
            default:
                uartPutChar('%');
                uartPutChar(c);
                break;
        }
    }
    va_end(args);
}

void memset(void *src, uint64_t numBytes, uint8_t val)
{
    for (int i = 0; i < numBytes; i++)
    {
        ((uint8_t *)src)[i] = val;
    }
}

void printMemLayout()
{
    printf("========== MEMORY LAYOUT ==========\n");
    printf(".text:  \t%p - %p\n", &_text_start,     &_text_end);
    printf(".rodata:\t%p - %p\n", &_rodata_start,   &_rodata_end);
    printf(".data:  \t%p - %p\n", &_data_start,     &_data_end);
    printf(".bss:   \t%p - %p\n", &_bss_start,      &_bss_end);
    printf("k img:  \t%p - %p\n", &_memory_start,   &_kernel_image_end);
    printf("memory: \t%p - %p\n", &_memory_start,   &_memory_end);
    printf("========== MEMORY LAYOUT ==========\n");
}
