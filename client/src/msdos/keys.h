/* keys.h -- the DOS client's key codes: printable ASCII, the ASCII controls below, and the
 * extended keys as 100h + their scan code. */
#ifndef KEYS_H
#define KEYS_H
#include <stdint.h>

#define K_OK    0x0D
#define K_BACK  0x1B
#define K_BS    0x08
#define K_UP    0x148
#define K_DOWN  0x150
#define K_LEFT  0x14B
#define K_RIGHT 0x14D
#define K_PGUP  0x149
#define K_PGDN  0x151
#define K_HOME  0x147
#define K_END   0x14F
#define K_DEL   0x153
#define K_HELP  0x13B   /* F1 */
#define K_SAVE  0x13C   /* F2 or Ctrl+S */
#define K_PUB   0x13D   /* F3: publish or unpublish the open post */
#define K_KILL  0x13E   /* F4: delete the open post */
#define K_CLEARFIELD 0x115  /* Ctrl+Y (Y's scan code) */

/* INT 16h AH=0's AX as a key code, or -1 for a key to drop */
int key_translate(uint16_t bios_ax);

#endif
