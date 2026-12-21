/* test_vmode.c -- vmode_pick: the video segment and mode for the BIOS mode (msdos/vmode.c). */
#include "vmode.h"
#include "tap.h"

static vmode_t v;

#define PICK(mode, force, s, m, set) do { \
    v = vmode_pick(mode, force); \
    CHECK_INT(v.seg, s); \
    CHECK_INT(v.mono, m); \
    CHECK_INT(v.set_mode, set); \
} while (0)

int main(void)
{
    PICK(7, 0, 0xB000, 1, 0);       /* MDA / Hercules */
    PICK(2, 0, 0xB800, 1, 0);       /* CGA 80x25 black and white */
    PICK(3, 0, 0xB800, 0, 0);       /* 80x25 colour */
    PICK(0, 0, 0xB800, 0, 3);
    PICK(1, 0, 0xB800, 0, 3);
    PICK(4, 0, 0xB800, 0, 3);
    PICK(5, 0, 0xB800, 0, 3);
    PICK(6, 0, 0xB800, 0, 3);
    PICK(0x13, 0, 0xB800, 0, 3);

    /* force overrides mono only */
    PICK(7, 'C', 0xB000, 0, 0);
    PICK(2, 'C', 0xB800, 0, 0);
    PICK(3, 'M', 0xB800, 1, 0);
    PICK(7, 'M', 0xB000, 1, 0);
    PICK(0, 'M', 0xB800, 1, 3);
    PICK(6, 'C', 0xB800, 0, 3);

    TAP_SUMMARY();
}
