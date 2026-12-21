/* doc.c -- a post's Markdown in memory, word-wrapped into screen lines (see doc.h). */
#include <string.h>
#include "platform.h"
#include "doc.h"

uint8_t doc[DOC_MAX];
uint16_t doc_len;
uint16_t doc_line[DOC_LINES];
uint16_t doc_lines;
uint16_t doc_changed_end;
static uint16_t old_line[DOC_LINES];

/* A UTF-8 continuation byte: part of the character before it */
#define CONT(c) (((c) & 0xC0) == 0x80)
#define NONE 0xFFFF

static uint8_t last;            /* set by next_line: the line runs to the end of the text */

/* The start of the line after the one starting at p */
static uint16_t next_line(uint16_t p)
{
    uint16_t q, space = NONE;
    uint8_t col = 0, c;
    last = 0;
    for (q = p; q < doc_len; q++) {
        c = doc[q];
        if (c == '\n')
            return q + 1;
        if (CONT(c) || c == '\r')
            continue;
        if (col == DOC_WIDTH) {
            if (c == ' ')
                return q + 1;           /* a space just past the edge ends the line */
            if (space != NONE)
                return space + 1;
            return q;                   /* one long word: cut it */
        }
        col++;
        if (c == ' ')
            space = q;
    }
    last = 1;
    return doc_len;
}

void doc_wrap_all(void)
{
    uint16_t p = 0;
    doc_lines = 0;
    for (;;) {
        doc_line[doc_lines++] = p;
        p = next_line(p);
        if (last || doc_lines == DOC_LINES)
            break;
    }
}

uint16_t doc_line_of(uint16_t pos)
{
    uint16_t lo = 0, hi = doc_lines - 1, mid;
    while (lo < hi) {
        mid = (lo + hi + 1) >> 1;
        if (doc_line[mid] <= pos)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}

uint16_t doc_edit(uint16_t at, uint16_t old_n, uint16_t new_n)
{
    uint16_t first, k, j, n, i, p, ns, target, old_count;

    first = doc_line_of(at);            /* line starts before the edit did not move */
    if (first)
        first--;                        /* a shorter first word may now fit on the line before */
    old_count = doc_lines;
    memcpy(old_line + first, doc_line + first, (old_count - first) * 2);
    k = first;
    p = doc_line[first];
    j = first + 1;
    for (;;) {
        ns = next_line(p);
        if (last) {
            doc_lines = k + 1;
            doc_changed_end = doc_lines == old_count ? doc_lines : DOC_ALL;
            break;
        }
        if (++k == DOC_LINES) {
            doc_lines = DOC_LINES;
            doc_changed_end = DOC_ALL;
            break;
        }
        doc_line[k] = ns;
        p = ns;
        if (ns < at + new_n)
            continue;
        /* past the edit: the same text wraps the same way, so meeting an old line start ends it */
        target = ns - new_n + old_n;
        while (j < old_count && old_line[j] < target)
            j++;
        if (j < old_count && old_line[j] == target) {
            n = old_count - j;
            if (k + n > DOC_LINES)
                n = DOC_LINES - k;
            for (i = 1; i < n; i++)
                doc_line[k + i] = old_line[j + i] + new_n - old_n;
            doc_lines = k + n;
            doc_changed_end = k == j ? k : DOC_ALL;
            break;
        }
    }
    /* the line before the edit only changed if its end moved */
    if (first + 1 < doc_lines && first + 1 < old_count && doc_line[first + 1] == old_line[first + 1]
        && doc_line[first + 1] <= at)
        first++;
    return first;
}

uint8_t doc_text(uint16_t i, char *out)
{
    uint16_t q = doc_line[i];
    uint16_t end = i + 1 < doc_lines ? doc_line[i + 1] : doc_len;
    uint8_t col = 0, c;

    while (q < end && col < DOC_WIDTH) {
        c = doc[q++];
        if (c == '\n')
            break;
        if (CONT(c) || c == '\r')
            continue;
        out[col++] = c >= 0x80 ? plat_glyph(doc + q - 1, doc + end) : c < 0x20 ? ' ' : c;
    }
    memset(out + col, ' ', DOC_WIDTH - col);
    out[DOC_WIDTH] = 0;
    return col;
}
