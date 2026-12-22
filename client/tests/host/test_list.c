/* test_list.c -- list_key: moving the selection in the DOS list widget (msdos/widgets.c, built
 * with LIST_LOGIC_ONLY so the drawing is left out). */
#include "platform.h"
#include "tap.h"

static const char *item(uint16_t i, void *ctx)
{
    (void)i;
    (void)ctx;
    return "";
}

int main(void)
{
    list_t l;

    l.row = 3; l.col = 1; l.width = 77; l.height = UI_ROWS - 1;     /* the post list's, 17 */
    l.count = 30; l.sel = 0; l.top = 0;
    l.item = item; l.ctx = 0; l.inactive = 0;

    CHECK_INT(list_key(&l, K_DOWN), LIST_MOVED);
    CHECK_INT(l.sel, 1);
    CHECK_INT(list_key(&l, K_UP), LIST_MOVED);
    CHECK_INT(l.sel, 0);
    CHECK_INT(list_key(&l, K_UP), LIST_EDGE_UP);
    CHECK_INT(l.sel, 0);
    CHECK_INT(list_key(&l, K_PGUP), LIST_EDGE_UP);

    /* a page is height-1, the last one clamped */
    CHECK_INT(list_key(&l, K_PGDN), LIST_MOVED);
    CHECK_INT(l.sel, 16);
    CHECK_INT(l.top, 0);
    CHECK_INT(list_key(&l, K_PGDN), LIST_MOVED);
    CHECK_INT(l.sel, 29);
    CHECK_INT(l.top, 13);           /* scrolled so the selection is the bottom row */
    CHECK_INT(list_key(&l, K_PGDN), LIST_EDGE_DOWN);
    CHECK_INT(list_key(&l, K_DOWN), LIST_EDGE_DOWN);
    CHECK_INT(l.sel, 29);

    CHECK_INT(list_key(&l, K_PGUP), LIST_MOVED);
    CHECK_INT(l.sel, 13);
    CHECK_INT(l.top, 13);
    CHECK_INT(list_key(&l, K_UP), LIST_MOVED);
    CHECK_INT(l.sel, 12);
    CHECK_INT(l.top, 12);           /* scrolled up one */
    CHECK_INT(list_key(&l, K_PGUP), LIST_MOVED);
    CHECK_INT(l.sel, 0);            /* clamped */

    CHECK_INT(list_key(&l, 'x'), LIST_NONE);
    CHECK_INT(list_key(&l, K_OK), LIST_NONE);
    CHECK_INT(l.sel, 0);

    /* an empty list */
    l.count = 0;
    CHECK_INT(list_key(&l, K_DOWN), LIST_EDGE_DOWN);
    CHECK_INT(list_key(&l, K_PGDN), LIST_EDGE_DOWN);

    TAP_SUMMARY();
}
