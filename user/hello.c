#include "syscall.h"
#include "ulib.h"

void draw_string(unsigned int *fb, unsigned int pitch_px,
                        int x, int y, const char *s,
                        unsigned int fg, unsigned int bg);

static int strlen_simple(const char *s)
{
    int n = 0;
    while (*s++) n++;
    return n;
}
#define SCALE 3

void _start()
{
    FramebufferInfo fb;
    get_framebuffer_info(&fb);

    unsigned int pitch_px = fb.pitch / (fb.bpp / 8);
    unsigned int *pixels = (unsigned int *)(unsigned long)fb.address;

    // Fill background dark blue
    for (unsigned int i = 0; i < fb.height; i++)
        for (unsigned int j = 0; j < fb.width; j++)
            pixels[i * pitch_px + j] = 0x00001A33;


    while(1)
    {
        char buf[21];
        int len = ltoa(get_ticks(), buf, sizeof(buf));
        int char_w = 8 * SCALE;
        int char_h = 8 * SCALE;
        int text_w = strlen_simple(buf) * char_w;

        int x = ((int)fb.width  - text_w) / 2;
        int y = ((int)fb.height - char_h) / 2;

        draw_string(pixels, pitch_px, x, y, buf, 0x00FFFFFF, 0x00001A33);


        tc_write(1, buf, len);
        sleep_ms(1000); // sleep 1 second
    }
}
