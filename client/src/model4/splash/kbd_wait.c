/* kbd_wait.c -- the splash screen's timed wait for a key (platform.h), by LS-DOS's clock. */
#include "platform.h"

char now[9];                        /* read by name in the asm */

/* @TIME: the clock into now, "HH:MM:SS" */
static void read_time(void) __naked
{
#asm
    push    ix
    push    iy
    ld      hl,_now
    ld      a,19
    rst     0x28
    pop     iy
    pop     ix
    ret
#endasm
}

/* Counts the clock's seconds going by, the first one a part second */
void kbd_wait(uint8_t seconds)
{
    char last;

    read_time();
    for (;;) {
        last = now[7];
        do {
            if (kbd_poll() >= 0)
                return;
            read_time();
        } while (now[7] == last);
        if (!seconds--)
            return;
    }
}
