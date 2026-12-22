/* splash.c -- the start-up screen (splash.h), as the Apple II client's splash/splash_main.c. */
#include <string.h>
#include "platform.h"
#include "splash.h"
#include "version.h"        /* VERSION, written by the machine's build.sh */

static void centred(uint8_t row, const char *s)
{
    con_put(row, (SCR_COLS - strlen(s)) / 2, s);
}

void splash(void)
{
    const uint8_t *p = splash_art;

    con_attr(A_NORMAL);
    con_clear();
    while (*p != 0xFF) {
        con_attr(p[2]);
        con_put(p[0], p[1], (const char *) p + 3);
        p += 3;
        while (*p++)
            ;
    }
    con_attr(A_NORMAL);
    centred(SCR_ROWS - 3, "FujiBlogger V" VERSION);
    centred(SCR_ROWS - 1, "Press any key...");
    kbd_wait(3);
}
