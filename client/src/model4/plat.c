/* plat.c -- the Model 4's keyboard poll and character mapping (platform.h). */
#include "platform.h"

/* @KBD: a waiting key, or -1 */
int kbd_poll(void) __naked
{
#asm
    push    ix
    push    iy
    ld      a,8
    rst     0x28
    pop     iy
    pop     ix
    ld      h,0
    ld      l,a
    ret     z
    ld      hl,-1
    ret
#endasm
}

char plat_glyph(const uint8_t *p, const uint8_t *end)
{
    (void) p;
    (void) end;
    return '?';
}
