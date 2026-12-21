/* vmode.h -- where the DOS client's text screen is, from the BIOS video mode at start-up. */
#ifndef VMODE_H
#define VMODE_H
#include <stdint.h>

typedef struct {
    uint16_t seg;       /* text page 0: B000h or B800h */
    uint8_t mono;       /* use the monochrome attributes */
    uint8_t set_mode;   /* BIOS mode to switch to, or 0 to keep the current one */
} vmode_t;

/* The screen for BIOS mode bios_mode with last row bios_rows (the byte at 40:84h: 24 for 25 lines,
 * 0 from an MDA or CGA BIOS); force is 0, 'M' (/M) or 'C' (/C) and overrides mono only */
vmode_t vmode_pick(uint8_t bios_mode, uint8_t bios_rows, uint8_t force);

#endif
