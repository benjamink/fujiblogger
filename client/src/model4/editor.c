/* editor.c -- the full-screen editor for a post's Markdown (doc.h).
 *
 * Rows 3-20 show the text, wrapped as the viewer wraps it; typing inserts. Keys, as the 4P has them
 * (CLEAR alone sends nothing, and Left sends the Backspace code):
 *   arrows move, SHIFT+Left/Right start/end of line, SHIFT+Up/Down a page,
 *   SHIFT+CLEAR deletes the character before the cursor, CTL+D the one under it,
 *   ENTER a new line, F1 saves, BREAK leaves, F3 shows the keys.
 *
 * Keys that are already waiting are handled before anything is drawn, and the screen is brought up to
 * date once the keyboard is quiet: from the column of the first change, and only as far as the old or
 * new text reaches on each row. */
#include <string.h>
#include "ui.h"
#include "doc.h"
#include "editor.h"

#define TOP   3                 /* first text row */
#define ROWS  18                /* rows 3-20 */
#define K_BS  0x1F              /* SHIFT+CLEAR */
#define K_DEL 0x04              /* CTL+D */

#define CONT(c) (((c) & 0xC0) == 0x80)

uint16_t ed_changed_from;
static uint8_t changed;         /* the text changed since editor() started */
static uint8_t shown;           /* a message is on the status row: keep the position off it until a key */

static uint16_t cur;            /* the cursor: a position in doc */
static uint16_t top;            /* first line shown */
static uint8_t want_col;        /* the column Up/Down aim for */
static char row[DOC_WIDTH + 1];
static uint8_t row_len[ROWS];   /* how far the text on each row reaches */

/* What the screen lacks: lines d_first..d_end-1 (d_end DOC_ALL: to the bottom), the first of them from
 * position d_at on; or all of it (d_full) */
static uint16_t d_first, d_end, d_at;
static uint8_t d_full;

/* @KBD: a waiting key, or -1 */
static int kbd_raw(void) __naked
{
#asm
    push    ix
    push    iy
    ld      a,8
    rst     0x28
    pop     iy
    pop     ix
    ld      h,0
    ld      l,a
    ret     z
    ld      hl,-1
    ret
#endasm
}

/* Line i on its row, from column `from` to where the old or the new text ends */
static void draw_line(uint16_t i, uint8_t from)
{
    uint8_t r = i - top, n, end;
    if (i < doc_lines)
        n = doc_text(i, row);
    else {
        memset(row, ' ', DOC_WIDTH);
        n = 0;
    }
    end = n > row_len[r] ? n : row_len[r];
    row_len[r] = n;
    if (end <= from)
        return;
    row[end] = 0;
    ui_text(TOP + r, 1 + from, row + from);
}

/* The last position a cursor can take on line i: before the next line's first character */
static uint16_t line_end(uint16_t i)
{
    return i + 1 < doc_lines ? doc_line[i + 1] - 1 : doc_len;
}

static uint8_t col_of(uint16_t i, uint16_t pos)
{
    uint16_t q;
    uint8_t col = 0;
    for (q = doc_line[i]; q < pos; q++)
        if (!CONT(doc[q]) && doc[q] != '\r')
            col++;
    return col;
}

static uint16_t pos_at(uint16_t i, uint8_t col)
{
    uint16_t q = doc_line[i], end = line_end(i);
    uint8_t c = 0;
    while (q < end && c < col) {
        if (doc[q] != '\r')
            c++;
        q++;
        while (q < end && CONT(doc[q]))
            q++;
    }
    return q;
}

/* "Line n  Col c  bytes/8192" at the right of the status row */
static void show_pos(uint16_t line)
{
    char *p = row;
    strcpy(p, "Line ");
    p = ui_dec(p + 5, line + 1);
    strcpy(p, "  Col ");
    p = ui_dec(p + 6, col_of(line, cur) + 1);
    *p++ = ' ';
    *p++ = ' ';
    p = ui_dec(p, doc_len);
    strcpy(p, "/8192");
    ui_put_clip(UI_STATUS, 50, 29, row);
}

static void message(const char *text)
{
    ui_put_clip(UI_STATUS, 1, 48, text);
    shown = text[0] != 0;
}

/* Brings the screen up to date and puts the cursor on it. Looks for a key after each row: one that is
 * waiting stops it, keeping what is left for later, and is returned (-1 when it finished). */
static int refresh(void)
{
    uint16_t line, i, to, lim;
    int key;

    line = doc_line_of(cur);
    if (line < top) {
        top = line;
        d_full = 1;
    } else if (line >= top + ROWS) {
        top = line - ROWS + 1;
        d_full = 1;
    }
    if (d_full) {
        d_full = 0;
        d_first = top;
        d_end = DOC_ALL;
        d_at = 0;
    }
    if (d_first != DOC_ALL) {
        to = top + ROWS;                           /* not ?: with ||: sccz80 miscompiles it */
        if (d_end < to)
            to = d_end;
        i = d_first;
        if (i < top) {
            i = top;
            d_at = 0;
        }
        while (i < to) {
            lim = i + 1 < doc_lines ? doc_line[i + 1] : doc_len;
            draw_line(i, col_of(i, d_at < lim ? d_at : lim));  /* what is before the edit did not move */
            i++;
            d_at = 0;
            if (i < to && (key = kbd_raw()) >= 0) {
                d_first = i;                       /* the rest, whole rows */
                return key;
            }
        }
    }
    d_first = DOC_ALL;
    d_end = 0;
    d_at = DOC_ALL;
    con_cursor(TOP + (line - top), 1 + col_of(line, cur));
    if ((key = kbd_raw()) >= 0)
        return key;
    if (!shown)
        show_pos(line);
    con_cursor(TOP + (line - top), 1 + col_of(line, cur));
    return -1;
}

/* After an edit at `at` that doc_edit() re-wrapped from line first */
static void edited(uint16_t at, uint16_t first)
{
    changed = 1;
    if (at < ed_changed_from)
        ed_changed_from = at;
    if (at < d_at)
        d_at = at;
    if (first < d_first)
        d_first = first;
    if (doc_changed_end == DOC_ALL || d_end == DOC_ALL)
        d_end = DOC_ALL;
    else if (doc_changed_end > d_end)
        d_end = doc_changed_end;
}

/* c at the cursor */
static void insert(uint8_t c)
{
    if (doc_len == DOC_MAX) {
        message("The post is full (8K).");
        return;
    }
    if (doc_lines >= DOC_LINES - 2) {
        message("Too many lines.");
        return;
    }
    memmove(doc + cur + 1, doc + cur, doc_len - cur);
    doc[cur] = c;
    doc_len++;
    edited(cur, doc_edit(cur, 0, 1));
    cur++;
}

/* Removes the character at position at (all its bytes) */
static void remove_at(uint16_t at)
{
    uint16_t end = at + 1;
    while (end < doc_len && CONT(doc[end]))
        end++;
    memmove(doc + at, doc + end, doc_len - end);
    doc_len -= end - at;
    edited(at, doc_edit(at, end - at, 0));
}

static const char *const help[] = {
    "Arrows             move",
    "SHIFT+Left/Right   start / end of the line",
    "SHIFT+Up/Down      a page up / down",
    "SHIFT+CLEAR        delete the character before the cursor",
    "CTL+D              delete the character under the cursor",
    "ENTER              new line",
    "F1                 save the post",
    "BREAK              leave (asks first if the text changed)",
    "",
    "Markdown: # heading, *italic*, **bold**, - list item, a blank line between paragraphs.",
    "",
    "Press any key."
};
#define HELP_N 12

uint8_t editor(const char *title, uint8_t (*save)(void), uint8_t start_changed)
{
    uint16_t line, i;
    uint8_t moved;
    int key;

    ui_frame("EDIT", "F1: Save");
    ui_put_clip(2, 1, DOC_WIDTH, title);
    ui_footer("F1: save   BREAK: leave   F3: keys   SHIFT+CLEAR: delete back   CTL+D: delete");
    doc_wrap_all();
    cur = 0;
    top = 0;
    want_col = 0;
    ed_changed_from = DOC_ALL;
    changed = start_changed;
    shown = 0;
    memset(row_len, 0, ROWS);
    d_full = 1;
    d_first = DOC_ALL;
    d_end = 0;
    d_at = DOC_ALL;
    ui_status("");

    for (;;) {
        key = kbd_raw();
        if (key < 0)
            key = refresh();
        if (key < 0)
            key = con_getkey();
        if (shown) {
            ui_status("");
            shown = 0;
        }
        line = doc_line_of(cur);
        moved = 1;

        if ((key >= 0x20 && key < 0x7F) || key == KEY_ENTER) {
            insert(key == KEY_ENTER ? '\n' : key);
        } else if (key == K_BS) {
            if (cur) {
                do
                    cur--;
                while (cur && CONT(doc[cur]));
                remove_at(cur);
            }
        } else if (key == K_DEL) {
            if (cur < doc_len)
                remove_at(cur);
        } else if (key == KEY_LEFT) {
            if (cur) {
                do
                    cur--;
                while (cur && CONT(doc[cur]));
            }
        } else if (key == KEY_RIGHT) {
            if (cur < doc_len) {
                cur++;
                while (cur < doc_len && CONT(doc[cur]))
                    cur++;
            }
        } else if (key == KEY_SLEFT) {
            cur = doc_line[line];
        } else if (key == KEY_SRIGHT) {
            cur = line_end(line);
        } else if (key == KEY_UP || key == KEY_SUP) {
            moved = 0;                             /* keeps the column it aims for */
            if (line == 0) {
                cur = 0;
            } else {
                /* not ?: here: sccz80 miscompiles it with || in the condition */
                i = ROWS - 1;
                if (key == KEY_UP)
                    i = 1;
                if (i > line)
                    i = line;
                cur = pos_at(line - i, want_col);
                if (key == KEY_SUP) {
                    top = top > ROWS - 1 ? top - (ROWS - 1) : 0;
                    d_full = 1;
                }
            }
        } else if (key == KEY_DOWN || key == KEY_SDOWN) {
            moved = 0;
            if (line + 1 >= doc_lines) {
                cur = doc_len;
            } else {
                i = ROWS - 1;
                if (key == KEY_DOWN)
                    i = 1;
                if (line + i >= doc_lines)
                    i = doc_lines - 1 - line;
                cur = pos_at(line + i, want_col);
                if (key == KEY_SDOWN) {
                    top += ROWS - 1;
                    if (top + ROWS > doc_lines)
                        top = doc_lines > ROWS ? doc_lines - ROWS : 0;
                    d_full = 1;
                }
            }
        } else if (key == KEY_F1) {
            while (refresh() >= 0)
                ;                                  /* keys typed after F1 are dropped */
            message("Saving...");
            if (save())
                return 1;
            shown = 1;                             /* save() said why on the status row */
            continue;
        } else if (key == KEY_BREAK) {
            if (!changed)
                return 0;
            while (refresh() >= 0)
                ;
            message("Leave without saving? Y/N");
            key = con_getkey();
            if (key == 'y' || key == 'Y')
                return 0;
            message("");
            continue;
        } else if (key == KEY_F3) {
            for (i = 0; i < ROWS; i++)
                ui_put_clip(TOP + i, 1, DOC_WIDTH, i < HELP_N ? help[i] : "");
            memset(row_len, DOC_WIDTH, ROWS);
            con_getkey();
            d_full = 1;
            continue;
        } else {
            continue;
        }
        if (moved) {
            line = doc_line_of(cur);
            want_col = col_of(line, cur);
        }
    }
}
