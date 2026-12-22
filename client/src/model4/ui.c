/* ui.c -- ui.h on the Model 4: the frame over nio-config's con_* console (80x24, no reverse video). */
#include <string.h>
#include "ui.h"

/* Model 4 block graphics (80h + a 2x3 cell bitmap): a line in the top / middle third of the cell */
#define RULE_TOP ((char) 0x83)
#define RULE_MID ((char) 0x8C)

static char tmp[CON_COLS + 1];

/* Arguments of text_raw, read by name in the asm */
uint8_t ui_r, ui_c;
char ui_buf[CON_COLS + 2];

/* @VDCTL B=3 puts the cursor at (ui_r,ui_c), @DSPLY writes ui_buf (ended by 03h: no new line), and the
   cursor goes back to 0,0. One SVC for the text, where con_put makes one per character. */
static void text_raw(void) __naked
{
#asm
    push    ix
    push    iy
    ld      a,(_ui_r)
    ld      h,a
    ld      a,(_ui_c)
    ld      l,a
    ld      b,3
    ld      a,15
    rst     0x28
    ld      hl,_ui_buf
    ld      a,10
    rst     0x28
    ld      hl,0                ; the cursor back to the corner (column 0 is blank), where it was
    ld      b,3
    ld      a,15
    rst     0x28
    pop     iy
    pop     ix
    ret
#endasm
}

void ui_text(uint8_t row, uint8_t col, const char *s)
{
    char *p = ui_buf;
    uint8_t c;
    while ((c = *s++) != 0 && p < ui_buf + CON_COLS)
        *p++ = c < 0x20 ? ' ' : c >= 0x7F ? '?' : c;
    *p = 3;
    ui_r = row;
    ui_c = col;
    text_raw();
}

void ui_put_clip(uint8_t row, uint8_t col, uint8_t width, const char *s)
{
    uint8_t n = strlen(s);
    if (n > width) n = width;
    memcpy(tmp, s, n);
    memset(tmp + n, ' ', width - n);
    tmp[width] = 0;
    ui_text(row, col, tmp);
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
    con_fill(UI_STATUS - 1, 0, CON_COLS, RULE_MID);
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

const char *const ui_editor_help[] = {
    "Arrows             move",
    "SHIFT+Left/Right   start / end of the line",
    "SHIFT+Up/Down      a page up / down",
    "SHIFT+CLEAR        delete the character before the cursor",
    "CTL+D              delete the character under the cursor",
    "ENTER              new line",
    "F1                 save the post",
    "BREAK              leave (asks first if the text changed)",
    "F2                 publish or unpublish the post, as last saved (Edit Posts)",
    "CTL+R              delete the post (Edit Posts; asks first)",
    "",
    "Markdown: # heading, *italic*, **bold**, - list item, a blank line between paragraphs.",
    "",
    "Press any key.",
    0
};
