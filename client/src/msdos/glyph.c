/* glyph.c -- UTF-8 to CP437 for the document view (platform.h's plat_glyph). */
#include "platform.h"

#define CONT(c) (((c) & 0xC0) == 0x80)

/* U+00A0-U+00FF in CP437, 0 where CP437 has no such character */
static const uint8_t latin1[96] = {
    /* A0 */ 0xFF, 0xAD, 0x9B, 0x9C, 0,    0x9D, 0,    0,
    /* A8 */ 0,    0,    0xA6, 0xAE, 0xAA, '-',  0,    0,
    /* B0 */ 0xF8, 0xF1, 0xFD, 0,    0,    0xE6, 0,    0xFA,
    /* B8 */ 0,    0,    0xA7, 0xAF, 0xAC, 0xAB, 0,    0xA8,
    /* C0 */ 0,    0,    0,    0,    0x8E, 0x8F, 0x92, 0x80,
    /* C8 */ 0,    0x90, 0,    0,    0,    0,    0,    0,
    /* D0 */ 0,    0xA5, 0,    0,    0,    0,    0x99, 0,
    /* D8 */ 0,    0,    0,    0,    0x9A, 0,    0,    0xE1,
    /* E0 */ 0x85, 0xA0, 0x83, 0,    0x84, 0x86, 0x91, 0x87,
    /* E8 */ 0x8A, 0x82, 0x88, 0x89, 0x8D, 0xA1, 0x8C, 0x8B,
    /* F0 */ 0,    0xA4, 0x95, 0xA2, 0x93, 0,    0x94, 0xF6,
    /* F8 */ 0,    0x97, 0xA3, 0x96, 0x81, 0,    0,    0x98
};

char plat_glyph(const uint8_t *p, const uint8_t *end)
{
    uint8_t c;

    if (p[0] >= 0xC2 && p[0] <= 0xDF) {
        if (end - p < 2 || !CONT(p[1]))
            return '?';
        /* lead C2 holds U+0080-U+00BF, C3 U+00C0-U+00FF */
        if (p[0] == 0xC3 || (p[0] == 0xC2 && p[1] >= 0xA0)) {
            c = latin1[(p[0] == 0xC3 ? 0x20 : -0x20) + (p[1] & 0x3F)];
            if (c)
                return (char)c;
        }
        return '?';
    }
    /* U+2000-U+203F: punctuation from a word processor */
    if (p[0] == 0xE2 && end - p >= 3 && p[1] == 0x80 && CONT(p[2])) {
        switch (p[2]) {
        case 0x93: case 0x94: return '-';
        case 0x98: case 0x99: return '\'';
        case 0x9C: case 0x9D: return '"';
        case 0xA6: return '.';
        }
    }
    return '?';
}
