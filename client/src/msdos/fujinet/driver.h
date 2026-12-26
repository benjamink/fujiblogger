/* driver.h -- finds fujinet-firmware's FUJINET.SYS and its FujiNet (driver.c), for main.c and net.c. */
#ifndef DRIVER_H
#define DRIVER_H
#include <stdint.h>

#define DRIVER_NONE   0   /* no FUJINET.SYS on INT F5h */
#define DRIVER_NIO    1   /* fujinet-nio's FUJINET.SYS, which does not take these calls */
#define DRIVER_SILENT 2   /* the driver is there, its FujiNet does not answer */
#define DRIVER_READY  3

/* The last driver_find()'s answer */
extern uint8_t driver_state;

/* Asks the driver for the FujiNet's network settings; takes 45 s when the FujiNet does not answer */
uint8_t driver_find(void);

/* The BIOS tick count, 18.2 a second, 0 again at midnight */
uint32_t bios_ticks(void);

/* 1 when a call that began at tick `start` and failed was the driver giving up on the FujiNet: it
 * waits 15 s for a reply, three times. A call the FujiNet refused fails sooner. (net.c) */
uint8_t driver_gave_up(uint32_t start, uint32_t now);

#endif
