#include "stddef.h"
#include "stdarg.h"
#include "stdbool.h"

#include "utils.h"
#include "kerneldef.h"
#include "regutils.h"
#include "riscv.h"

#include "printf.h"
#include "FCL_error.h"

bool is_supervisor = false;
uint8_t getHartID()
{
    uint8_t hartId = UINT8_MAX;
    GET_CSR_REG(MACHINE_HART_ID, hartId);
    return hartId;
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
    // printf("========== MEMORY LAYOUT ==========\n");
    // printf(".text:  \t%p - %p\n", &_text_start,     &_text_end);
    // printf(".rodata:\t%p - %p\n", &_rodata_start,   &_rodata_end);
    // printf(".data:  \t%p - %p\n", &_data_start,     &_data_end);
    // printf(".bss:   \t%p - %p\n", &_bss_start,      &_bss_end);
    // printf("k img:  \t%p - %p\n", &_memory_start,   &_kernel_image_end);
    // printf("memory: \t%p - %p\n", &_memory_start,   &_memory_end);
    // printf("========== MEMORY LAYOUT ==========\n");
}

void FCL_assert(const char *file, int line, const char *func, const char *condition, FCL_Error errorCode)
{
    printf("%s:%d - %s: Condition %s failed with error code %x\n",
        file, line, func, condition, errorCode);
    asm volatile("wfi");
}