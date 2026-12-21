/* vmode.c -- the DOS client's choice of text screen (vmode.h). */
#include "vmode.h"

vmode_t vmode_pick(uint8_t bios_mode, uint8_t bios_rows, uint8_t force)
{
    vmode_t v;

    v.seg = 0xB800;
    v.set_mode = 0;
    switch (bios_mode) {
    case 7:                 /* MDA or Hercules */
        v.seg = 0xB000;
        v.mono = 1;
        break;
    case 2:                 /* 80x25 black and white: a composite or mono monitor on a CGA */
        v.mono = 1;
        break;
    case 3:
        v.mono = 0;
        break;
    default:                /* 40 columns or graphics */
        v.mono = 0;
        v.set_mode = 3;
    }
    if (!v.set_mode && bios_rows && bios_rows != 24)
        v.set_mode = bios_mode;     /* EGA/VGA 43 or 50 lines: setting the mode again gives 25 */
    if (force == 'M')
        v.mono = 1;
    else if (force == 'C')
        v.mono = 0;
    return v;
}
