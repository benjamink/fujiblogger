/* ui.c -- see ui.h. */
#include <string.h>
#include "ui.h"
#include "ui_widgets.h"

/* Model 4 block graphics (80h + a 2x3 cell bitmap): a line in the top / middle third of the cell */
#define RULE_TOP ((char) 0x83)
#define RULE_MID ((char) 0x8C)

static char tmp[CON_COLS + 1];

void ui_put_clip(uint8_t row, uint8_t col, uint8_t width, const char *s)
{
    uint8_t n = strlen(s);
    if (n > width) n = width;
    memcpy(tmp, s, n);
    memset(tmp + n, ' ', width - n);
    tmp[width] = 0;
    con_put(row, col, tmp);
}

void ui_frame(const char *title, const char *hint)
{
    con_clear();
    con_put(0, 1, "FUJIBLOGGER");
    con_put(0, 14, title);
    if (hint)
        con_put(0, CON_COLS - 1 - strlen(hint), hint);
    con_fill(1, 0, CON_COLS, RULE_TOP);
}

void ui_footer(const char *text)
{
    con_fill(21, 0, CON_COLS, RULE_MID);
    msg_draw(UI_FOOT, text);
}

void ui_status(const char *text)
{
    msg_draw(UI_STATUS, text);
}

void ui_status_wait(const char *text)
{
    ui_status(text);
    con_getkey();
}

char *ui_dec(char *p, uint16_t v)
{
    char t[6];
    uint8_t n = 0;
    do { t[n++] = '0' + v % 10; v /= 10; } while (v);
    while (n) *p++ = t[--n];
    return p;
}
