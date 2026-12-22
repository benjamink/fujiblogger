/* main.c -- the DOS client's start-up: switches, Ctrl+C and Ctrl+Break, the FujiNet transport
 * (net_init for shared/nio_net.c), then the screen and FujiBlogger itself (shared/app.c).
 *
 * Two builds of the same sources (support/msdos/build.sh):
 *   FUJIBLOG.EXE  fujinet-nio-lib's msdos-serial: the program drives the COM port itself
 *   FUJIBLF5.EXE  -DFB_F5, its msdos-f5: requests go through FUJINET.SYS (NIO) on INT F5h */
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <dos.h>
#include "fujinet-nio.h"
#include "fn_msdos.h"
#include "app.h"
#include "net.h"
#include "platform.h"
#include "splash.h"

#ifdef FB_F5
#define USAGE "Usage: FUJIBLF5 [/M] [/C] [/S]\r\n"
#else
#define USAGE "Usage: FUJIBLOG [/M] [/C] [/S] [/COM2]\r\n"
#endif

static void say(const char *s)
{
    write(1, s, strlen(s));
}

/* 1 when a (with its slash) is the switch s, in any case */
static uint8_t is_switch(const char *a, const char *s)
{
    if (*a != '/')
        return 0;
    for (a++; *a && *s; a++, s++)
        if ((*a & 0xDF) != *s && *a != *s)
            return 0;
    return !*a && !*s;
}

#ifndef FB_F5
/* 1 when FUJINET.SYS (NIO) answers its detect call on INT F5h, as fujinet-nio-lib's msdos-f5 asks */
static uint8_t f5_driver(void)
{
    union REGS regs;
    struct SREGS sregs;

    if (!_dos_getvect(FN_MSDOS_F5_INT))     /* an unset vector would crash the call */
        return 0;
    memset(&regs, 0, sizeof(regs));
    memset(&sregs, 0, sizeof(sregs));
    regs.x.ax = FN_MSDOS_F5_DETECT;
    regs.x.cflag = 1;
    int86x(FN_MSDOS_F5_INT, &regs, &regs, &sregs);
    return !(regs.x.cflag & INTR_CF) && regs.x.ax == FN_MSDOS_F5_RESPONSE;
}
#endif

void net_init(void)
{
    fn_init();          /* the COM port, or FUJINET.SYS; fn_raw_call() tries again if this fails */
}

int main(int argc, char **argv)
{
    uint8_t force = 0, snow = 0;
    int i, rc;

    for (i = 1; i < argc; i++) {
        if (is_switch(argv[i], "M"))
            force = 'M';
        else if (is_switch(argv[i], "C"))
            force = 'C';
        else if (is_switch(argv[i], "S"))
            snow = 1;
#ifndef FB_F5
        else if (is_switch(argv[i], "COM2"))
            fn_msdos_serial_set_com(2);
#endif
        else {
            say(USAGE
                "  /M     monochrome\r\n"
                "  /C     colour\r\n"
                "  /S     no snow on a CGA (slower)\r\n"
#ifndef FB_F5
                "  /COM2  the FujiNet is on COM2, not COM1\r\n"
#endif
                );
            return 1;
        }
    }

    /* Watcom's handlers for both: INT 23h and INT 1Bh return to the program, never to DOS's
     * terminate, so the screen is always put back */
    signal(SIGINT, SIG_IGN);
    signal(SIGBREAK, SIG_IGN);

#ifdef FB_F5
    /* An unset vector would crash the detect call */
    if (!_dos_getvect(FN_MSDOS_F5_INT) || !fn_msdos_ioctl_find_drive()) {
        say("FUJINET.SYS (NIO) is not loaded. Use FUJIBLOG.EXE to talk to the FujiNet directly.\r\n");
        return 2;
    }
#else
    /* The driver owns the UART: both reading it would garble every exchange */
    if (f5_driver()) {
        say("FUJINET.SYS is loaded: use FUJIBLF5.EXE.\r\n");
        return 2;
    }
#endif

    atexit(video_done);
    video_init(force, snow);
    splash();
    rc = app_run();
    video_done();
    return rc;
}
