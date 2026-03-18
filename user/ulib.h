#pragma once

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
