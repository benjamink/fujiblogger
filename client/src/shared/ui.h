/* ui.h -- FujiBlogger's screen frame, over the platform's console (platform.h). */
#ifndef UI_H
#define UI_H
#include "platform.h"
#include <stdint.h>

/* Clears the screen; row 0 "FUJIBLOGGER  <title>" with <hint> on the right, a rule under it. */
void ui_frame(const char *title, const char *hint);
/* Key help on the UI_FOOT row, under a rule. */
void ui_footer(const char *text);
/* A one-line message on the status row (replaces the previous one). */
void ui_status(const char *text);
/* ui_status(text) then waits for a key. */
void ui_status_wait(const char *text);
/* Writes s at row/col in one go: control characters show as spaces. Not on the bottom row's last
 * column, where the screen may scroll. */
void ui_text(uint8_t row, uint8_t col, const char *s);
/* Writes at most width characters of s at row/col (as ui_text) and blanks the rest of the width. */
void ui_put_clip(uint8_t row, uint8_t col, uint8_t width, const char *s);
/* Decimal digits of v at p; returns the end (not NUL-terminated). */
char *ui_dec(char *p, uint16_t v);

#endif
