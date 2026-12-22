/* video.c -- the DOS client's console (console.h): text written straight into video memory,
 * the cursor and keyboard through INT 10h and INT 16h. BIOS calls only, for DOS 2 on an 8086. */
#include <i86.h>
#include <conio.h>
#include "platform.h"
#include "vmode.h"

/* Attributes by role: A_NORMAL A_BRIGHT A_REVERSE A_BORDER A_TITLE A_STATUS. The mono table keeps
 * to what an MDA shows plainly (no 01h, the underline bit); the colour one is white on blue, and
 * its black-on-grey selection bar stays the lightest thing on a greyscale monitor. */
static const uint8_t attr_mono[6] = { 0x07, 0x0F, 0x70, 0x07, 0x0F, 0x0F };
static const uint8_t attr_colour[6] = { 0x17, 0x1F, 0x70, 0x1B, 0x1E, 0x1E };

static uint16_t __far *vram;
static const uint8_t *attrs = attr_mono;      /* video_init() picks the table */
static uint16_t cur_attr;       /* the attribute, already in the high byte */
static uint8_t snow_safe;
static uint8_t old_mode, old_rows, mode_set;
static uint8_t active;          /* between video_init() and video_done() */
static uint16_t old_shape;      /* the cursor shape DOS had */
static uint16_t shape;          /* ours, for con_cursor() */
static uint8_t cursor_on;

/* INT 16h AH=1, returning the flags: zero flag (40h) set means no key is waiting */
extern uint8_t bios_kbd_flags(void);
#pragma aux bios_kbd_flags = \
    "mov ah,1" \
    "int 16h" \
    "lahf" \
    value [ah] \
    modify [ax];

static void int10(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    union REGS r;

    r.w.ax = ax;
    r.w.bx = bx;
    r.w.cx = cx;
    r.w.dx = dx;
    int86(0x10, &r, &r);
}

static uint16_t cursor_shape(void)
{
    union REGS r;

    r.h.ah = 3;
    r.h.bh = 0;
    int86(0x10, &r, &r);
    return r.w.cx;
}

#pragma intrinsic(inp, _disable, _enable)

/* On a CGA, wait for horizontal retrace (3DAh bit 0) so the write doesn't snow */
#define SNOW_WAIT() do { \
    while (inp(0x3DA) & 1) ; \
    while (!(inp(0x3DA) & 1)) ; \
} while (0)

/* video memory for (row, col), or NULL off the screen; *n is cut to the row */
static uint16_t __far *cell(uint8_t row, uint8_t col, uint8_t *n)
{
    if (row >= SCR_ROWS || col >= SCR_COLS)
        return 0;
    if (*n > SCR_COLS - col)
        *n = SCR_COLS - col;
    return vram + row * SCR_COLS + col;
}

/* Store w at p; under /S inside a horizontal retrace, with interrupts off so none delays it */
#define STORE(p, w) do { \
    if (snow_safe) { \
        _disable(); \
        SNOW_WAIT(); \
        *(p) = (w); \
        _enable(); \
    } else { \
        *(p) = (w); \
    } \
} while (0)

void video_init(uint8_t force, uint8_t snow)
{
    union REGS r;
    vmode_t v;

    r.h.ah = 0x0F;
    int86(0x10, &r, &r);
    old_mode = r.h.al & 0x7F;
    old_rows = *(uint8_t __far *)MK_FP(0x40, 0x84);
    old_shape = cursor_shape();
    v = vmode_pick(old_mode, old_rows, force);
    mode_set = v.set_mode;
    if (mode_set)
        int10(mode_set, 0, 0, 0);
    shape = cursor_shape();
    if (shape & 0x2000)         /* left hidden: the BIOS default */
        shape = v.seg == 0xB000 ? 0x0B0C : 0x0607;
    vram = (uint16_t __far *)MK_FP(v.seg, 0);
    attrs = v.mono ? attr_mono : attr_colour;
    snow_safe = snow && v.seg == 0xB800;
    con_attr(A_NORMAL);
    con_cursor_off();
    active = 1;
}

/* Once, whether from main() or atexit() */
void video_done(void)
{
    if (!active)
        return;
    active = 0;
    if (mode_set) {
        int10(old_mode, 0, 0, 0);
        /* back to 43/50 lines (the 8x8 font) or 28 (8x14) in a text mode */
        if ((old_mode <= 3 || old_mode == 7) && old_rows && old_rows != 24)
            int10(old_rows >= 42 ? 0x1112 : 0x1111, 0, 0, 0);
    } else {
        cur_attr = 0x0700;      /* leave the screen in DOS's grey */
        con_clear();
        int10(0x0200, 0, 0, 0);
    }
    int10(0x0100, 0, old_shape, 0);
}

void con_attr(uint8_t role)
{
    cur_attr = (uint16_t)attrs[role] << 8;
}

void con_clear(void)
{
    uint8_t row;

    for (row = 0; row < SCR_ROWS; row++)
        con_fill(row, 0, SCR_COLS, ' ');
}

void con_put(uint8_t row, uint8_t col, const char *s)
{
    uint8_t n = 80;
    uint16_t __far *p = cell(row, col, &n);

    if (!p)
        return;
    for (; n && *s; n--, p++) {
        uint16_t w = cur_attr | (uint8_t)*s++;

        STORE(p, w);
    }
}

void con_fill(uint8_t row, uint8_t col, uint8_t n, char c)
{
    uint16_t __far *p = cell(row, col, &n);
    uint16_t w = cur_attr | (uint8_t)c;

    if (!p)
        return;
    for (; n; n--, p++)
        STORE(p, w);
}

void con_cursor(uint8_t row, uint8_t col)
{
    int10(0x0200, 0, 0, ((uint16_t)row << 8) | col);
    if (!cursor_on) {
        int10(0x0100, 0, shape, 0);
        cursor_on = 1;
    }
}

/* Shape 2000h hides the cursor on a CGA and later; an MDA ignores it, so park it below row 24 too */
void con_cursor_off(void)
{
    int10(0x0100, 0, 0x2000, 0);
    int10(0x0200, 0, 0, (uint16_t)SCR_ROWS << 8);
    cursor_on = 0;
}

int con_getkey(void)
{
    union REGS r;
    int k;

    do {
        r.h.ah = 0;
        int86(0x16, &r, &r);
        k = key_translate(r.w.ax);
    } while (k < 0);
    return k;
}

int kbd_poll(void)
{
    union REGS r;

    if (bios_kbd_flags() & 0x40)
        return -1;
    r.h.ah = 0;
    int86(0x16, &r, &r);
    return key_translate(r.w.ax);
}

/* Timed by the BIOS tick count at 40:6Ch, 18.2 a second */
void kbd_wait(uint8_t seconds)
{
    volatile uint16_t __far *ticks = (volatile uint16_t __far *)MK_FP(0x40, 0x6C);
    uint16_t start = *ticks;

    while (kbd_poll() < 0 && (uint16_t)(*ticks - start) < seconds * 18u)
        ;
}
