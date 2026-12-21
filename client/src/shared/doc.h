/* doc.h -- a post's Markdown in memory, word-wrapped into screen lines. The viewer and the editor share it. */
#ifndef DOC_H
#define DOC_H
#include <stdint.h>

#define DOC_MAX   8192          /* bytes of Markdown */
#define DOC_WIDTH 78            /* characters a screen line */
#define DOC_LINES 800           /* screen lines */
#define DOC_ALL   0xFFFF

extern uint8_t doc[DOC_MAX];
extern uint16_t doc_len;
/* Where each screen line starts. Every position 0..doc_len is on one: text that ends with a newline
 * has an empty last line. A line ends at a newline, or at the last space that keeps it within
 * DOC_WIDTH characters (a longer word is cut). UTF-8 continuation bytes and CRs take no room. */
extern uint16_t doc_line[DOC_LINES];
extern uint16_t doc_lines;

void doc_wrap_all(void);
/* The line holding position pos */
uint16_t doc_line_of(uint16_t pos);
/* After old_n bytes at `at` were replaced by new_n (doc and doc_len already changed): re-wraps from
 * the line before the edit until the lines meet the old ones again. Returns the first line that may
 * have changed; doc_changed_end is the line where unchanged lines start again, or DOC_ALL when the
 * line count changed (every line from there on moved). */
uint16_t doc_edit(uint16_t at, uint16_t old_n, uint16_t new_n);
extern uint16_t doc_changed_end;
/* Line i as DOC_WIDTH characters and a NUL in out: a byte of 80h or more as the platform shows it
 * (plat_glyph: '?' on the 4, where 80h-BFh are block graphics), control characters spaces, padded with
 * spaces. Returns the length before the padding. */
uint8_t doc_text(uint16_t i, char *out);

#endif
