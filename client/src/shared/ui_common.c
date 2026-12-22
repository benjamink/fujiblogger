/* ui_common.c -- the parts of ui.h that are the same on every machine. */
#include "ui.h"

char *ui_dec(char *p, uint16_t v)
{
    char t[6];
    uint8_t n = 0;
    do { t[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}
