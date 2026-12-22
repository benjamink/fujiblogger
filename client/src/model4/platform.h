/* platform.h -- what the shared code (src/shared/) needs of the TRS-80 Model 4/4P: the screen layout,
 * logical keys and their names, and nio-config's 80x24 console and widgets. */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
#include "trs80_console.h"
#include "trs80_keys.h"
#include "ui_widgets.h"

#define SCR_COLS  80
#define SCR_ROWS  24
#define UI_TOP    3     /* first content row */
#define UI_ROWS   18    /* content rows: 3-20 */
#define UI_STATUS 22    /* message row */
#define UI_FOOT   23    /* key help row */
#define UI_BAR_CHAR '*'       /* a whole cell of a stats bar */

#define A_NORMAL  0           /* colour roles are the DOS console's: the 4 has none */
#define con_attr(role) ((void) 0)

/* Logical keys, in con_getkey()'s codes. CLEAR alone sends nothing, and Left sends the Backspace code. */
#define K_BACK  KEY_BREAK
#define K_OK    KEY_ENTER
#define K_UP    KEY_UP
#define K_DOWN  KEY_DOWN
#define K_LEFT  KEY_LEFT
#define K_RIGHT KEY_RIGHT
#define K_PGUP  KEY_SUP
#define K_PGDN  KEY_SDOWN
#define K_HOME  KEY_SLEFT
#define K_END   KEY_SRIGHT
#define K_BS    0x1F    /* SHIFT+CLEAR */
#define K_DEL   0x04    /* CTL+D */
#define K_SAVE  KEY_F1
#define K_HELP  KEY_F3
#define K_PUB   KEY_F2  /* publish or unpublish the open post */
#define K_KILL  0x12    /* CTL+R: delete ("remove") the open post */

/* Key names for key help, joined to other literals */
#define KN_BACK       "BREAK"
#define KN_OK         "ENTER"
#define KN_SAVE       "F1"
#define KN_HELP       "F3"
#define KN_PUB        "F2"
#define KN_KILL       "CTL+R"
#define KN_PAGE       "SHIFT+Up/Down"
#define KN_BS         "SHIFT+CLEAR"     /* the editor's K_BS */
#define KN_DEL        "CTL+D"           /* the editor's K_DEL */
#define KN_FIELD_BS   "Left"            /* field_edit: delete the last character */
#define KN_CLEARFIELD "SHIFT+Left"      /* field_edit: clear the field */

/* A waiting key in con_getkey()'s codes, or -1 */
int kbd_poll(void);
/* Waits for a key, but no longer than about this many seconds (only in the splash program, splash/) */
void kbd_wait(uint8_t seconds);
/* The display character for a byte >= 80h at p (a UTF-8 lead or a stray byte): always '?' on the 4,
 * where 80h-BFh are block graphics */
char plat_glyph(const uint8_t *p, const uint8_t *end);
/* The editor's help screen, NULL-terminated */
extern const char *const ui_editor_help[];

#endif
