/* ui.h -- FujiBlogger screen frame over nio-config's con_* console (80x24, no reverse video). */
#ifndef UI_H
#define UI_H
#include <stdint.h>
#include "trs80_console.h"
#include "trs80_keys.h"

#define UI_TOP    3     /* first content row */
#define UI_STATUS 22    /* message row */
#define UI_FOOT   23    /* key help row */

/* Clears the screen; row 0 "FUJIBLOGGER  <title>" with <hint> on the right, a rule on row 1. */
void ui_frame(const char *title, const char *hint);
/* Key help on the bottom row, under a rule on row 21. */
void ui_footer(const char *text);
/* A one-line message on the status row (replaces the previous one). */
void ui_status(const char *text);
/* ui_status(text) then waits for a key. */
void ui_status_wait(const char *text);
/* Writes s at row/col in one LS-DOS call (@DSPLY): control characters show as spaces, and characters
 * outside ASCII as '?'. Not on row 23's last column, where the screen would scroll. */
void ui_text(uint8_t row, uint8_t col, const char *s);
/* Writes at most width characters of s at row/col (as ui_text) and blanks the rest of the width. */
void ui_put_clip(uint8_t row, uint8_t col, uint8_t width, const char *s);
/* Decimal digits of v at p; returns the end (not NUL-terminated). */
char *ui_dec(char *p, uint16_t v);

#endif
