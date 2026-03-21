// doomgeneric platform implementation for TauCeti OS

#include "doomgeneric.h"
#include "stdio.h"
#include "string.h"

#include "../syscall.h"

#define O_RDONLY  0
#define O_WRONLY  1
#define SEEK_SET  0

// ─── VirtIO input event ────────────────────────────────────────────────────
// Matches the layout produced by virtio-input (same as Linux input_event
// minus the 64-bit timestamp fields that virtio omits).
typedef struct {
    unsigned short type;
    unsigned short code;
    unsigned int   value;
} InputEvent;

#define EV_SYN  0
#define EV_KEY  1

// ─── Linux key codes ───────────────────────────────────────────────────────
#define LK_ESC        1
#define LK_BACKSPACE  14
#define LK_TAB        15
#define LK_ENTER      28
#define LK_LCTRL      29
#define LK_LSHIFT     42
#define LK_RSHIFT     54
#define LK_LALT       56
#define LK_SPACE      57
#define LK_CAPSLOCK   58
#define LK_F1         59
#define LK_F2         60
#define LK_F3         61
#define LK_F4         62
#define LK_F5         63
#define LK_F6         64
#define LK_F7         65
#define LK_F8         66
#define LK_F9         67
#define LK_F10        68
#define LK_MINUS      12
#define LK_EQUAL      13
#define LK_COMMA      51
#define LK_DOT        52
#define LK_F11        87
#define LK_F12        88
#define LK_RCTRL      97
#define LK_RALT       100
#define LK_UP         103
#define LK_LEFT       105
#define LK_RIGHT      106
#define LK_DOWN       108
#define LK_PAUSE      119

// ASCII values for Linux keycodes 2–50 (number row + three letter rows).
// 0 means "handled by the switch above or not a printable key".
static const char s_lkAscii[49] = {
    '1','2','3','4','5','6','7','8','9','0', // 2–11  (number row)
      0,  0,                                 // 12=minus  13=equal  (switch handles these)
      0,  0,                                 // 14=bspc   15=tab    (switch handles these)
    'q','w','e','r','t','y','u','i','o','p', // 16–25 (QWERTY top row)
      0,  0,  0,                             // 26=[  27=]  28=enter
      0,                                     // 29=lctrl
    'a','s','d','f','g','h','j','k','l',     // 30–38 (home row)
      0,  0,  0,  0,                         // 39=;  40='  41=`  42=lshift
      0,                                     // 43=backslash
    'z','x','c','v','b','n','m',             // 44–50 (bottom row)
};

// ─── Doom key codes (from doomkeys.h) ──────────────────────────────────────
#define DK_RIGHTARROW 0xae
#define DK_LEFTARROW  0xac
#define DK_UPARROW    0xad
#define DK_DOWNARROW  0xaf
#define DK_STRAFE_L   0xa0
#define DK_STRAFE_R   0xa1
#define DK_FIRE       0xa3          // KEY_FIRE  — abstract fire token
#define DK_USE        0xa2          // KEY_USE   — abstract use/open token
#define DK_ESCAPE     27
#define DK_ENTER      13
#define DK_TAB        9
#define DK_BACKSPACE  0x7f
#define DK_PAUSE      0xff
#define DK_EQUALS     0x3d
#define DK_MINUS      0x2d
#define DK_RSHIFT     (0x80+0x36)   // run
#define DK_RALT       (0x80+0x38)   // strafe modifier
#define DK_F1         (0x80+0x3b)
#define DK_F2         (0x80+0x3c)
#define DK_F3         (0x80+0x3d)
#define DK_F4         (0x80+0x3e)
#define DK_F5         (0x80+0x3f)
#define DK_F6         (0x80+0x40)
#define DK_F7         (0x80+0x41)
#define DK_F8         (0x80+0x42)
#define DK_F9         (0x80+0x43)
#define DK_F10        (0x80+0x44)
#define DK_F11        (0x80+0x57)
#define DK_F12        (0x80+0x58)

static int linuxKeyToDoom(unsigned short code)
{
    switch (code)
    {
        case LK_UP:       return DK_UPARROW;
        case LK_DOWN:     return DK_DOWNARROW;
        case LK_LEFT:     return DK_LEFTARROW;
        case LK_RIGHT:    return DK_RIGHTARROW;
        case LK_ENTER:    return DK_ENTER;
        case LK_ESC:      return DK_ESCAPE;
        case LK_TAB:      return DK_TAB;
        case LK_SPACE:    return DK_USE;         // use/open
        case LK_LCTRL:
        case LK_RCTRL:    return DK_FIRE;       // fire
        case LK_LSHIFT:
        case LK_RSHIFT:   return DK_RSHIFT;    // run
        case LK_LALT:
        case LK_RALT:     return DK_RALT;      // strafe modifier
        case LK_COMMA:    return DK_STRAFE_L;
        case LK_DOT:      return DK_STRAFE_R;
        case LK_MINUS:    return DK_MINUS;
        case LK_EQUAL:    return DK_EQUALS;
        case LK_BACKSPACE:return DK_BACKSPACE;
        case LK_PAUSE:    return DK_PAUSE;
        case LK_F1:       return DK_F1;
        case LK_F2:       return DK_F2;
        case LK_F3:       return DK_F3;
        case LK_F4:       return DK_F4;
        case LK_F5:       return DK_F5;
        case LK_F6:       return DK_F6;
        case LK_F7:       return DK_F7;
        case LK_F8:       return DK_F8;
        case LK_F9:       return DK_F9;
        case LK_F10:      return DK_F10;
        case LK_F11:      return DK_F11;
        case LK_F12:      return DK_F12;
        default:
            // Letter and digit keys: look up ASCII value from table
            if (code >= 2 && code <= 50) {
                char c = s_lkAscii[code - 2];
                if (c) return c;
            }
            return -1;
    }
}

// ─── State ─────────────────────────────────────────────────────────────────
static int            s_kbdFd  = -1;
static unsigned char *s_fbAddr = NULL;  // user VA of the mapped framebuffer
static unsigned int   s_pitch  = 0;    // framebuffer bytes per row

// ─── DG callbacks ──────────────────────────────────────────────────────────

void DG_Init()
{
    int fbFd = (int)tc_open("/dev/fb0", O_WRONLY);
    if (fbFd >= 0)
    {
        FBMapInfo info;
        if (tc_ioctl(fbFd, FBIOMAP, (long)&info) == 0)
        {
            s_fbAddr = (unsigned char *)info.addr;
            s_pitch  = info.pitch;
        }
        tc_close(fbFd);
    }
    s_kbdFd = (int)tc_open("/dev/kbd", O_RDONLY);
}

void DG_DrawFrame()
{
    if (!s_fbAddr) return;

    for (int y = 0; y < DOOMGENERIC_RESY; ++y)
    {
        memcpy(s_fbAddr + (unsigned)y * s_pitch,
               DG_ScreenBuffer + y * DOOMGENERIC_RESX,
               DOOMGENERIC_RESX * sizeof(pixel_t));
    }
}

void DG_SleepMs(uint32_t ms)
{
    sleep_ms(ms);
}

uint32_t DG_GetTicksMs()
{
    // QEMU virt timebase is 10 MHz
    long ticks = get_ticks();
    return (uint32_t)(ticks / 10000);
}

int DG_GetKey(int *pressed, unsigned char *doomKey)
{
    if (s_kbdFd < 0) return 0;

    InputEvent ev;
    while (tc_read_file(s_kbdFd, &ev, sizeof(ev)) == (long)sizeof(ev))
    {
        if (ev.type != EV_KEY) continue;
        if (ev.value == 2)     continue;    // ignore auto-repeat

        int dk = linuxKeyToDoom(ev.code);
        if (dk < 0)            continue;    // unmapped key

        *pressed = (int)ev.value;           // 1 = press, 0 = release
        *doomKey  = (unsigned char)dk;
        return 1;
    }
    return 0;
}

void DG_SetWindowTitle(const char *title)
{
    (void)title;
}

// ─── Entry point ───────────────────────────────────────────────────────────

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
        neg  = 1;
        uval = (unsigned long)(-(val + 1)) + 1;
    }
    else
    {
        uval = (unsigned long)val;
    }

    do {
        tmp[i++] = '0' + (char)(uval % 10);
        uval /= 10;
    } while (uval > 0);

    if (neg)
        tmp[i++] = '-';

    if (i >= bufsize)
        i = bufsize - 1;

    int len = i;
    for (int j = 0; j < len; j++)
        buf[j] = tmp[len - 1 - j];

    buf[len] = '\0';
    return len;
}

void _start()
{
    char *argv[] = { "doom", 0 };
    doomgeneric_Create(1, argv);

    while (1)
    {
        doomgeneric_Tick();
    }
}
