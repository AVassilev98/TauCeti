#include "stddef.h"
#include "stdarg.h"
#include "stdbool.h"

#include "utils.h"
#include "kerneldef.h"
#include "regutils.h"
#include "riscv.h"

bool is_supervisor = false;
uint8_t getHartID()
{
    uint8_t hartId = UINT8_MAX;
    GET_CSR_REG(MACHINE_HART_ID, hartId);
    return hartId;
}

void uartPutChar(char c)
{
    volatile char *uart_ptr = (char *)(UART_ADDRESS);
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
    va_start(args, line);
    vprintf(line, args);
    va_end(args);
}

void vprintf(char *line, va_list args)
{
    char c = '\0';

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
            case 's':
                {
                    const char *str_it = va_arg(args, const char*);
                    while (*str_it)
                    {
                        uartPutChar(*str_it);
                        str_it++;
                    }
                    break;
                }
            case '%':
                uartPutChar('%');
                break;
            default:
                uartPutChar('%');
                uartPutChar(c);
                break;
        }
    }
}

void memset(void *src, uint64_t numBytes, uint8_t val)
{
    for (int i = 0; i < numBytes; i++)
    {
        ((uint8_t *)src)[i] = val;
    }
}

int strcmp(const char* s1, const char* s2)
{
    while(*s1 && (*s1 == *s2))
    {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

void endianB2L_64(uint64_t *out, uint64_t *in, size_t count)
{
    uint64_t tmp = 0;
    uint8_t *bytePtr = NULL;
    for (size_t i = 0; i < count; i++)
    {
        bytePtr = (uint8_t *)&in[i];
        tmp = (uint64_t)bytePtr[0] << 56
            | (uint64_t)bytePtr[1] << 48
            | (uint64_t)bytePtr[2] << 40
            | (uint64_t)bytePtr[3] << 32
            | (uint64_t)bytePtr[4] << 24
            | (uint64_t)bytePtr[5] << 16
            | (uint64_t)bytePtr[6] << 8
            | (uint64_t)bytePtr[7] << 0;
        out[i] = tmp;
    }
}

void endianB2L_32(uint32_t *out, uint32_t *in, size_t count)
{
    uint32_t tmp = 0;
    uint8_t *bytePtr = NULL;
    for (size_t i = 0; i < count; i++)
    {
        bytePtr = (uint8_t *)&in[i];
        tmp = (uint32_t)bytePtr[0] << 24
            | (uint32_t)bytePtr[1] << 16
            | (uint32_t)bytePtr[2] << 8
            | (uint32_t)bytePtr[3] << 0;
        out[i] = tmp;
    }
}

void endianB2L_16(uint16_t *out, uint16_t *in, size_t count)
{
    uint16_t tmp = 0;
    uint8_t *bytePtr = NULL;
    for (size_t i = 0; i < count; i++)
    {
        bytePtr = (uint8_t *)&in[i];
        tmp = (uint16_t)bytePtr[0] << 8
            | (uint16_t)bytePtr[1] << 0;
        out[i] = tmp;
    }
}

uint64_t hexStrToUint(char *str)
{
    uint64_t value = 0;
    while (*str == '0' || *str == 'X' || *str == 'x')
    {
        str++;
    }

    while (*str)
    {
        value *= 16;
        if (*str >= 'a' && *str <= 'f')
        {
            value += *str - 'a' + 10;
        }
        else if (*str >= 'A' && *str <= 'F')
        {
            value += *str - 'A' + 10;
        }
        else if (*str >= '0' && *str <= '9')
        {
            value += *str - '0';
        }
        else {
            return UINT64_MAX;
        }
        str++;
    }

    return value;
}

void printMemLayout()
{
    printf("========== MEMORY LAYOUT ==========\n");
    printf(".text:  \t%p - %p\n", &_text_start,     &_text_end);
    printf(".rodata:\t%p - %p\n", &_rodata_start,   &_rodata_end);
    printf(".data:  \t%p - %p\n", &_data_start,     &_data_end);
    printf(".bss:   \t%p - %p\n", &_bss_start,      &_bss_end);
    printf("k img:  \t%p - %p\n", &_memory_start,   &_kernel_image_end);
    printf("memory: \t%p - %p\n", &_memory_start,   (uint64_t)&_memory_start + (uint64_t)&_memory_size);
    printf("========== MEMORY LAYOUT ==========\n");
}
