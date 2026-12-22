/* console.h -- the DOS client's 80x25 text console: direct writes to video memory, the BIOS for
 * the cursor and keyboard (video.c). */
#ifndef CONSOLE_H
#define CONSOLE_H
#include <stdint.h>

/* Attribute roles for con_attr(), each with a monochrome and a colour attribute */
#define A_NORMAL  0
#define A_BRIGHT  1
#define A_REVERSE 2     /* the selection bar */
#define A_BORDER  3
#define A_TITLE   4
#define A_STATUS  5

/* Pick the screen for the current BIOS mode (force: 0, 'M' or 'C'; snow: wait for retrace on a
 * CGA) and hide the cursor. video_done() puts back the mode and the cursor shape; once only, so
 * atexit() can call it too. */
void video_init(uint8_t force, uint8_t snow);
void video_done(void);

/* Writes use the attribute last set by con_attr() (A_NORMAL at start) and stop at column 80 */
void con_attr(uint8_t role);
void con_clear(void);
void con_put(uint8_t row, uint8_t col, const char *s);
void con_fill(uint8_t row, uint8_t col, uint8_t n, char c);
/* Move the cursor and show it; con_cursor_off() hides it */
void con_cursor(uint8_t row, uint8_t col);
void con_cursor_off(void);
/* Wait for a key, in keys.h's codes */
int con_getkey(void);

#endif
