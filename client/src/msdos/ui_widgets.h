/* ui_widgets.h -- the DOS client's list and text-field widgets over the con_* console, with
 * nio-config's API. The selected row is reverse video and marked with a CP437 arrow, so it shows
 * on a monitor that has no reverse video. */
#ifndef UI_WIDGETS_H
#define UI_WIDGETS_H
#include <stdint.h>

/* ---- list ---- */
typedef const char *(*list_item_fn)(uint16_t index, void *ctx);

typedef struct {
    uint8_t row, col, width, height;    /* screen rectangle */
    uint16_t count;                     /* items known */
    uint16_t sel, top;                  /* selected index, first visible index */
    list_item_fn item;
    void *ctx;
    uint8_t inactive;                   /* not the focused pane: '-' and no reverse on the selected row */
} list_t;

enum { LIST_NONE = 0, LIST_MOVED = 1, LIST_EDGE_UP = 2, LIST_EDGE_DOWN = 3 };

void list_draw(const list_t *l);
void list_draw_row(const list_t *l, uint8_t r);     /* row r of the window (0..height-1) */
/* Up/Down move one, PgUp/PgDn move height-1 (clamped). Returns LIST_MOVED when the selection
 * changed, LIST_EDGE_UP / LIST_EDGE_DOWN for a move up from the first / down from the last item,
 * LIST_NONE for any other key. */
int list_key(list_t *l, int key);
/* list_key, then redraws only what moved: the two rows involved, or the whole list when it scrolled. */
int list_key_draw(list_t *l, int key);

/* ---- text field ---- */
/* Edits buf (room for max+1 bytes) at row/col, shown through a `width` window that scrolls to
 * the end, with the cursor at the end. Enter accepts (returns 1); Esc restores the original text
 * and returns 0. Backspace deletes the last character, Ctrl+Y clears the field. Printable ASCII
 * is added at the end. max must be <= 255. */
int field_edit(char *buf, uint8_t max, uint8_t row, uint8_t col, uint8_t width);

/* ---- messages ---- */
/* Blanks columns 1-78 of row and writes text from column 2, up to column 77 */
void msg_draw(uint8_t row, const char *text);

#endif
