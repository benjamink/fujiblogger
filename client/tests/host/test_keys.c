/* test_keys.c -- key_translate: INT 16h AX to the DOS client's key codes (msdos/keys.c). */
#include "keys.h"
#include "tap.h"

int main(void)
{
    /* extended keys: AL 00h, scan code in AH */
    CHECK_INT(key_translate(0x4800), K_UP);
    CHECK_INT(key_translate(0x5000), K_DOWN);
    CHECK_INT(key_translate(0x4B00), K_LEFT);
    CHECK_INT(key_translate(0x4D00), K_RIGHT);
    CHECK_INT(key_translate(0x4900), K_PGUP);
    CHECK_INT(key_translate(0x5100), K_PGDN);
    CHECK_INT(key_translate(0x4700), K_HOME);
    CHECK_INT(key_translate(0x4F00), K_END);
    CHECK_INT(key_translate(0x5300), K_DEL);
    CHECK_INT(key_translate(0x3B00), K_HELP);
    CHECK_INT(key_translate(0x3C00), K_SAVE);
    CHECK_INT(key_translate(0x3D00), K_PUB);
    CHECK_INT(key_translate(0x3E00), K_KILL);
    CHECK_INT(key_translate(0x3F00), -1);       /* F5: unused */
    CHECK_INT(key_translate(0x0000), -1);       /* Ctrl+Break */

    /* grey keys: AL E0h, treated like the scan code */
    CHECK_INT(key_translate(0x48E0), K_UP);
    CHECK_INT(key_translate(0x53E0), K_DEL);
    CHECK_INT(key_translate(0x51E0), K_PGDN);

    /* ASCII control keys */
    CHECK_INT(key_translate(0x011B), K_BACK);
    CHECK_INT(key_translate(0x1C0D), K_OK);
    CHECK_INT(key_translate(0xE00D), K_OK);     /* keypad Enter */
    CHECK_INT(key_translate(0x0E08), K_BS);
    CHECK_INT(key_translate(0x1F13), K_SAVE);   /* Ctrl+S */
    CHECK_INT(key_translate(0x1519), K_CLEARFIELD); /* Ctrl+Y */
    CHECK_INT(key_translate(0x0F09), -1);       /* Tab */
    CHECK_INT(key_translate(0x0E7F), -1);       /* Ctrl+Backspace */

    /* printable ASCII passes through */
    CHECK_INT(key_translate(0x3920), ' ');
    CHECK_INT(key_translate(0x1E61), 'a');
    CHECK_INT(key_translate(0x2B7E), '~');      /* AL 7Eh may carry any scan code */
    CHECK_INT(key_translate(0x0041), 'A');      /* Alt+65 */

    /* Alt+numpad above 7Fh: zero scan code, dropped */
    CHECK_INT(key_translate(0x0000 | 0xE9), -1);
    CHECK_INT(key_translate(0x00E0), -1);       /* Alt+224, not a grey key */
    CHECK_INT(key_translate(0x0080), -1);

    /* the extended codes stay clear of ASCII */
    CHECK(K_UP >= 0x100 && K_DOWN >= 0x100 && K_LEFT >= 0x100 && K_RIGHT >= 0x100);
    CHECK(K_PGUP >= 0x100 && K_PGDN >= 0x100 && K_HOME >= 0x100 && K_END >= 0x100);
    CHECK(K_DEL >= 0x100 && K_SAVE >= 0x100 && K_HELP >= 0x100 && K_CLEARFIELD >= 0x100);
    CHECK_INT(K_OK, 0x0D);
    CHECK_INT(K_BACK, 0x1B);
    CHECK_INT(K_BS, 0x08);

    TAP_SUMMARY();
}
