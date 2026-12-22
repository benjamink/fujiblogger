/* ui.c -- ui.h on DOS: an 80x25 CP437 double-line frame over the direct-VRAM console. Rows: 0 top
 * edge, 1 title, 2 rule, 3 subtitle (UI_TOP-1), 4-21 content, 22 rule, 23 status, 24 bottom edge
 * with the key help. */
#include <string.h>
#include "ui.h"

#define BOX_TL  ((char) 0xC9)   /* double line corners and edges */
#define BOX_TR  ((char) 0xBB)
#define BOX_BL  ((char) 0xC8)
#define BOX_BR  ((char) 0xBC)
#define BOX_H   ((char) 0xCD)
#define BOX_V   "\xBA"
#define RULE_L  ((char) 0xC7)   /* single line rule meeting the double sides */
#define RULE_R  ((char) 0xB6)
#define RULE_H  ((char) 0xC4)

static char tmp[SCR_COLS + 1];

/* A row of the frame: left end, the inside filled with mid, right end */
static void edge(uint8_t row, char left, char mid, char right)
{
    con_fill(row, 0, 1, left);
    con_fill(row, 1, SCR_COLS - 2, mid);
    con_fill(row, SCR_COLS - 1, 1, right);
}

/* Columns before the frame's right edge from col */
static uint8_t room(uint8_t col)
{
    return col < SCR_COLS - 1 ? SCR_COLS - 1 - col : 0;
}

void ui_text(uint8_t row, uint8_t col, const char *s)
{
    char *p = tmp;
    char *end = tmp + room(col);
    uint8_t c;

    while ((c = (uint8_t) *s++) != 0 && p < end)
        *p++ = c < 0x20 || c == 0x7F ? ' ' : (char) c;
    *p = 0;
    con_put(row, col, tmp);
}

void ui_put_clip(uint8_t row, uint8_t col, uint8_t width, const char *s)
{
    uint8_t n = strlen(s);

    if (width > room(col))
        width = room(col);
    if (n > width)
        n = width;
    memcpy(tmp, s, n);
    memset(tmp + n, ' ', width - n);
    tmp[width] = 0;
    ui_text(row, col, tmp);
}

void ui_frame(const char *title, const char *hint)
{
    uint8_t row;

    con_cursor_off();          /* the editor leaves it on; the Model 4's con_clear parks it */
    con_attr(A_NORMAL);
    con_clear();
    con_attr(A_BORDER);
    edge(0, BOX_TL, BOX_H, BOX_TR);
    edge(2, RULE_L, RULE_H, RULE_R);
    edge(UI_STATUS - 1, RULE_L, RULE_H, RULE_R);
    edge(UI_FOOT, BOX_BL, BOX_H, BOX_BR);
    for (row = 1; row < UI_FOOT; row++) {
        if (row == 2 || row == UI_STATUS - 1)
            continue;
        con_put(row, 0, BOX_V);
        con_put(row, SCR_COLS - 1, BOX_V);
    }
    con_attr(A_TITLE);
    con_put(1, 2, "FUJIBLOGGER");
    con_attr(A_BRIGHT);
    ui_text(1, 15, title);
    con_attr(A_NORMAL);
    if (hint)
        ui_text(1, SCR_COLS - 2 - strlen(hint), hint);
}

void ui_footer(const char *text)
{
    uint8_t n = 0;

    con_attr(A_BORDER);
    edge(UI_FOOT, BOX_BL, BOX_H, BOX_BR);
    con_attr(A_NORMAL);
    tmp[n++] = ' ';
    while (*text && n < SCR_COLS - 5)
        tmp[n++] = *text++;
    tmp[n++] = ' ';
    tmp[n] = 0;
    ui_text(UI_FOOT, 2, tmp);
}

void ui_status(const char *text)
{
    con_attr(A_STATUS);
    msg_draw(UI_STATUS, text);
    con_attr(A_NORMAL);
}

void ui_status_wait(const char *text)
{
    ui_status(text);
    con_getkey();
}

const char *const ui_editor_help[] = {
    "Arrows             move",
    "Home / End         start / end of the line",
    "PgUp / PgDn        a page up / down",
    "Backspace          delete the character before the cursor",
    "Del                delete the character under the cursor",
    "Enter              new line",
    "F2 or Ctrl+S       save the post",
    "Esc                leave (asks first if the text changed)",
    "F3                 publish or unpublish the post, as last saved (Edit Posts)",
    "F4                 delete the post (Edit Posts; asks first)",
    "F1                 these keys",
    "",
    "Markdown: # heading, *italic*, **bold**, - list item,",
    "a blank line between paragraphs.",
    "",
    "Press any key.",
    0
};
