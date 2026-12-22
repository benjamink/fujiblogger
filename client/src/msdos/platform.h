/* platform.h -- what the shared code (src/shared/) needs of an MS-DOS PC: the screen layout,
 * logical keys and their names, and the direct-VRAM console. */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
#include "console.h"
#include "keys.h"
#include "ui_widgets.h"

#ifdef FB_F5
#include "fn_msdos.h"
/* nio_net.c: FUJINET.SYS reports its own serial timeout as an IOError with a diagnostic error */
#define NIO_LINK_LOST() (fn_msdos_ioctl_last_diag_error() != 0)
#endif

#define SCR_COLS  80
#define SCR_ROWS  25
#define UI_TOP    4     /* first content row; row 3 is for a subtitle */
#define UI_ROWS   18    /* content rows: 4-21 */
#define UI_STATUS 23    /* message row */
#define UI_FOOT   24    /* key help row */
#define UI_BAR_CHAR '\xDB'     /* a whole cell of a stats bar: CP437 full block */

/* Key names for key help, joined to other literals (the K_* codes are in keys.h) */
#define KN_BACK       "Esc"
#define KN_OK         "Enter"
#define KN_SAVE       "F2"
#define KN_HELP       "F1"
#define KN_PUB        "F3"
#define KN_KILL       "F4"
#define KN_PAGE       "PgUp/PgDn"
#define KN_BS         "Backspace"       /* the editor's K_BS */
#define KN_DEL        "Del"             /* the editor's K_DEL */
#define KN_FIELD_BS   "Backspace"       /* field_edit: delete the last character */
#define KN_CLEARFIELD "Ctrl+Y"          /* field_edit: clear the field */

/* A waiting key in con_getkey()'s codes, or -1 */
int kbd_poll(void);
/* Waits for a key, but no longer than about this many seconds */
void kbd_wait(uint8_t seconds);
/* The display character for a byte >= 80h at p (a UTF-8 lead or a stray byte), in CP437, '?' for
 * what CP437 lacks */
char plat_glyph(const uint8_t *p, const uint8_t *end);
/* The editor's help screen, NULL-terminated */
extern const char *const ui_editor_help[];

#endif
