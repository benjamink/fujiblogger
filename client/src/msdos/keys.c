/* keys.c -- INT 16h key words to the DOS client's key codes (keys.h). */
#include "keys.h"

int key_translate(uint16_t bios_ax)
{
    uint8_t al = (uint8_t)bios_ax, ah = (uint8_t)(bios_ax >> 8);

    /* extended keys: AL 00h, or E0h for the grey keys of an enhanced keyboard; a zero scan code
     * is Ctrl+Break or Alt+numpad 224 */
    if ((al == 0 || al == 0xE0) && ah) {
        switch (ah) {
        case 0x48: case 0x50: case 0x4B: case 0x4D:
        case 0x49: case 0x51: case 0x47: case 0x4F:
        case 0x53: case 0x3B: case 0x3C: case 0x3D: case 0x3E:
            return 0x100 | ah;
        }
        return -1;
    }
    switch (al) {
    case 0x0D: return K_OK;
    case 0x1B: return K_BACK;
    case 0x08: return K_BS;
    case 0x13: return K_SAVE;
    case 0x19: return K_CLEARFIELD;
    }
    /* drops the other controls, and 80h-FFh: Alt+numpad codes or a national keyboard's CP437 */
    return al >= 0x20 && al <= 0x7E ? al : -1;
}
