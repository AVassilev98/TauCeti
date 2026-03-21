// doomgeneric platform implementation for TauCeti OS

#include "doomgeneric.h"

#include "../syscall.h"

static uint32_t *s_framebuffer = 0;
static uint32_t s_screenWidth = 0;

void DG_Init()
{
    FramebufferInfo fb;
    get_framebuffer_info(&fb);

    s_framebuffer = (uint32_t *)(unsigned long long)fb.addr;
    s_screenWidth = fb.width;
}

void DG_DrawFrame()
{
    if (s_framebuffer)
    {
        for (int y = 0; y < DOOMGENERIC_RESY; ++y)
        {
            uint32_t *dst = s_framebuffer + y * s_screenWidth;
            pixel_t *src = DG_ScreenBuffer + y * DOOMGENERIC_RESX;
            for (int x = 0; x < DOOMGENERIC_RESX; ++x)
                dst[x] = src[x];
        }
    }
}

void DG_SleepMs(uint32_t ms)
{
    sleep_ms(ms);
}

uint32_t DG_GetTicksMs()
{
    // get_ticks returns raw timer ticks; convert to milliseconds
    // QEMU virt timebase is 10MHz
    long ticks = get_ticks();
    return (uint32_t)(ticks / 10000);
}

int DG_GetKey(int* pressed, unsigned char* doomKey)
{
    (void)pressed;
    (void)doomKey;
    return 0;
}

void DG_SetWindowTitle(const char *title)
{
    (void)title;
}


static inline int ltoa(long val, char *buf, int bufsize)
{
    char tmp[21];
    int i = 0;
    int neg = 0;
    unsigned long uval;

    if (bufsize <= 0)
        return 0;

    if (val < 0)
    {
        neg = 1;
        uval = (unsigned long)(-(val + 1)) + 1;
    }
    else
    {
        uval = (unsigned long)val;
    }

    // Generate digits in reverse
    do
    {
        tmp[i++] = '0' + (char)(uval % 10);
        uval /= 10;
    } while (uval > 0);

    if (neg)
        tmp[i++] = '-';

    // Check if it fits (need room for null terminator)
    if (i >= bufsize)
        i = bufsize - 1;

    // Reverse into output buffer
    int len = i;
    for (int j = 0; j < len; j++)
        buf[j] = tmp[len - 1 - j];

    buf[len] = '\0';
    return len;
}

void _start()
{
    char *argv[] = { "doom", "-playdemo", 0 };
    doomgeneric_Create(2, argv);

    while (1)
    {
        doomgeneric_Tick();
    }
}
