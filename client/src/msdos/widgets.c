/* widgets.c -- ui_widgets.h on DOS. LIST_LOGIC_ONLY leaves out everything that draws, for the
 * host tests. */
#include <string.h>
#include "platform.h"

#define MARK_SEL ((char) 0x10)          /* CP437 right-pointing triangle */

static void list_scroll(list_t *l)
{
    if (l->sel < l->top)
        l->top = l->sel;
    else if (l->sel >= l->top + l->height)
        l->top = l->sel - l->height + 1;
}

int list_key(list_t *l, int key)
{
    uint16_t page = l->height - 1;

    if (key == K_UP || key == K_PGUP) {
        if (l->sel == 0)
            return LIST_EDGE_UP;
        if (key == K_UP)
            l->sel--;
        else
            l->sel = l->sel > page ? l->sel - page : 0;
    } else if (key == K_DOWN || key == K_PGDN) {
        if (l->count == 0 || l->sel + 1 >= l->count)
            return LIST_EDGE_DOWN;
        if (key == K_DOWN)
            l->sel++;
        else
            l->sel = l->sel + page < l->count ? l->sel + page : l->count - 1;
    } else {
        return LIST_NONE;
    }
    list_scroll(l);
    return LIST_MOVED;
}

#ifndef LIST_LOGIC_ONLY

static char linebuf[SCR_COLS + 1];

/* One list row as a single padded string, control bytes as spaces */
void list_draw_row(const list_t *l, uint8_t r)
{
    uint8_t n = 0, sel = 0, c;
    uint16_t idx = l->top + r;
    const char *s;

    if (r >= l->height)
        return;
    if (idx < l->count) {
        sel = idx == l->sel;
        linebuf[n++] = sel ? (l->inactive ? '-' : MARK_SEL) : ' ';
        linebuf[n++] = ' ';
        s = l->item(idx, l->ctx);
        while ((c = (uint8_t) *s++) != 0 && n < l->width)
            linebuf[n++] = c < 0x20 || c == 0x7F ? ' ' : (char) c;
    }
    while (n < l->width)
        linebuf[n++] = ' ';
    linebuf[n] = 0;
    if (sel && !l->inactive)
        con_attr(A_REVERSE);
    con_put(l->row + r, l->col, linebuf);
    con_attr(A_NORMAL);
}

void list_draw(const list_t *l)
{
    uint8_t r;

    for (r = 0; r < l->height; r++)
        list_draw_row(l, r);
}

int list_key_draw(list_t *l, int key)
{
    uint16_t old_sel = l->sel, old_top = l->top;
    int r = list_key(l, key);

    if (r != LIST_MOVED)
        return r;
    if (l->top != old_top) {
        list_draw(l);
    } else {
        list_draw_row(l, (uint8_t) (old_sel - l->top));
        list_draw_row(l, (uint8_t) (l->sel - l->top));
    }
    return r;
}

static char undo[256];

/* The last width-1 characters of buf, so the cursor after them stays in the window; returns
 * the cursor's column */
static uint8_t field_draw(const char *buf, uint8_t len, uint8_t row, uint8_t col, uint8_t width)
{
    uint8_t start = len > width - 1 ? len - (width - 1) : 0;
    uint8_t n = len - start;

    memcpy(linebuf, buf + start, n);
    memset(linebuf + n, ' ', width - n);
    linebuf[width] = 0;
    con_put(row, col, linebuf);
    return col + n;
}

int field_edit(char *buf, uint8_t max, uint8_t row, uint8_t col, uint8_t width)
{
    uint8_t len;
    int key;

    if (width > SCR_COLS - 1 - col)            /* keep off the frame's right edge */
        width = SCR_COLS - 1 - col;
    strncpy(undo, buf, sizeof(undo) - 1);
    undo[sizeof(undo) - 1] = 0;
    len = (uint8_t) strlen(buf);
    for (;;) {
        con_cursor(row, field_draw(buf, len, row, col, width));
        key = con_getkey();
        if (key == K_OK || key == K_BACK || key < 0) {
            if (key != K_OK) {
                strcpy(buf, undo);
                len = (uint8_t) strlen(buf);
            }
            field_draw(buf, len, row, col, width);
            con_cursor_off();
            return key == K_OK;
        }
        if (key == K_BS) {
            if (len)
                buf[--len] = 0;
        } else if (key == K_CLEARFIELD) {
            len = 0;
            buf[0] = 0;
        } else if (key >= 0x20 && key < 0x7F && len < max) {
            buf[len++] = (char) key;
            buf[len] = 0;
        }
    }
}

void msg_draw(uint8_t row, const char *text)
{
    uint8_t n = 0, c;

    linebuf[n++] = ' ';
    while ((c = (uint8_t) *text++) != 0 && n < SCR_COLS - 3)
        linebuf[n++] = c < 0x20 || c == 0x7F ? ' ' : (char) c;
    while (n < SCR_COLS - 2)
        linebuf[n++] = ' ';
    linebuf[n] = 0;
    con_put(row, 1, linebuf);
}

#endif
