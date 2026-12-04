/* fb4p.c -- FujiBlogger for the TRS-80 Model 4/4P: main menu, post list, network status, configuration.
 * Talks to the FujiBlogger server through the fujinet-nio NetworkDevice (nionet.c); JSON fields are
 * picked out by the FujiNet (JSON Pointer queries), as the Apple II client does. */
#include <string.h>
#include "ui.h"
#include "ui_widgets.h"
#include "nionet.h"
#include "settings.h"

extern void trs80_nio_init(void);

#define MAX_POSTS 20
#define ID_LEN    36
#define TITLE_MAX 70

static char url[URL_MAX + 120];
static char val[256];               /* one JSON query result */
static char sel[24];                /* a JSON Pointer */
static char line[CON_COLS + 1];
static char ids[MAX_POSTS][ID_LEN + 1];
static char titles[MAX_POSTS][TITLE_MAX + 1];
static uint8_t published[MAX_POSTS];
static uint8_t post_count;

/* ---- server requests ---- */

static void mkurl(const char *path, uint8_t with_key)
{
    strcpy(url, server_url);
    strcat(url, path);
    if (with_key && api_key[0]) {
        strcat(url, strchr(path, '?') ? "&key=" : "?key=");
        strcat(url, api_key);
    }
}

/* Puts "<what> (HTTP nnn)" or a transport message on the status row. */
static void report(const char *what, uint16_t http)
{
    char *p = line;
    strcpy(p, what);
    p += strlen(p);
    if (http) {
        memcpy(p, " (HTTP ", 7);
        p = ui_dec(p + 7, http);
        *p++ = ')';
        if (http == 401)
            { strcpy(p, ": check the API key"); p += strlen(p); }
    } else if (net_err) {
        strcpy(p, ": FujiNet not answering");
        p += strlen(p);
    } else {
        strcpy(p, ": no reply from the server");
        p += strlen(p);
    }
    *p = 0;
    ui_status(line);
}

/* GET path; on HTTP 200 the handle stays open for queries. */
static uint8_t get(const char *path, uint8_t with_key, const char *what)
{
    uint16_t http;
    mkurl(path, with_key);
    if (!net_open(NET_GET, url, 0, 0)) {
        report(what, 0);
        return 0;
    }
    http = net_http_status();
    if (http != 200) {
        report(what, http);
        net_close();
        return 0;
    }
    return 1;
}

/* JSON Pointer query on the open response; the value (empty if missing) is in val. */
static uint8_t query(const char *pointer)
{
    if (!net_query(pointer) || net_read(val, sizeof(val)) == 0xFFFF) {
        val[0] = 0;
        return 0;
    }
    return 1;
}

/* sel = "/<i>/<field>" */
static const char *item_ptr(uint8_t i, const char *field)
{
    char *p = sel;
    *p++ = '/';
    p = ui_dec(p, i);
    *p++ = '/';
    strcpy(p, field);
    return sel;
}

/* ---- posts ---- */

static uint8_t load_posts(void)
{
    uint8_t i;
    post_count = 0;
    if (!get("/api/posts/summaries", 1, "Could not load posts"))
        return 0;
    for (i = 0; i < MAX_POSTS; i++) {
        if (!query(item_ptr(i, "id")) || strlen(val) != ID_LEN)
            break;
        strcpy(ids[i], val);
        query(item_ptr(i, "title"));
        val[TITLE_MAX] = 0;
        strcpy(titles[i], val);
        query(item_ptr(i, "published"));
        published[i] = val[0] == '1' || val[0] == 'T';
        post_count++;
    }
    net_close();
    return 1;
}

static const char *post_row(uint16_t i, void *ctx)
{
    (void) ctx;
    line[0] = published[i] ? '*' : ' ';
    line[1] = ' ';
    strcpy(line + 2, titles[i]);
    return line;
}

static void list_posts(void)
{
    list_t l;
    int key;
    char *p;

    ui_frame("POSTS", "BREAK: Back");
    ui_status("Loading posts...");
    if (!load_posts()) {
        con_getkey();
        return;
    }
    p = line;
    p = ui_dec(p, post_count);
    strcpy(p, post_count == 1 ? " post   (* = published)" : " posts   (* = published)");
    con_put(UI_TOP - 1, 1, line);
    ui_footer("Up/Down: move   SHIFT+Up/Down: page   BREAK: back");
    if (post_count == 0) {
        ui_status("No posts yet.");
    } else {
        ui_status("");
        l.row = UI_TOP; l.col = 1; l.width = 77; l.height = 17;
        l.count = post_count; l.sel = 0; l.top = 0;
        l.item = post_row; l.ctx = 0; l.inactive = 0;
        list_draw(&l);
    }
    for (;;) {
        key = con_getkey();
        if (key == KEY_BREAK || key == 'q' || key == 'Q')
            return;
        if (post_count)
            list_key_draw(&l, key);
    }
}

/* ---- network status ---- */

static void network_status(void)
{
    int key;
    for (;;) {
        ui_frame("NETWORK STATUS", "BREAK: Back");
        con_put(UI_TOP, 2, "Server URL:");
        ui_put_clip(UI_TOP, 15, 64, server_url);
        con_put(UI_TOP + 1, 2, "API key:");
        con_put(UI_TOP + 1, 15, api_key[0] ? "set" : "not set (posts cannot be listed or changed)");
        ui_footer("T: test the server   BREAK: back");
        key = con_getkey();
        if (key == KEY_BREAK || key == 'q' || key == 'Q')
            return;
        if (key != 't' && key != 'T')
            continue;
        con_put(UI_TOP + 3, 2, "GET /api/ping ...");
        if (get("/api/ping", 0, "Ping failed")) {
            query("/ok");
            net_close();
            con_put(UI_TOP + 3, 20, val[0] == 'T' ? "OK" : "unexpected reply");
            con_put(UI_TOP + 4, 2, "API key ...");
            if (get("/api/posts/summaries", 1, "API key rejected")) {
                net_close();
                con_put(UI_TOP + 4, 20, "accepted");
                ui_status("");
            }
        }
        ui_status_wait("Press any key.");
    }
}

/* ---- configuration ---- */

static const char *const config_labels[] = { "Server URL", "API key" };

static void configuration(void)
{
    uint8_t sel_row = 0, i;
    int key;
    for (;;) {
        ui_frame("CONFIGURATION", "BREAK: Back");
        for (i = 0; i < 2; i++) {
            con_put(UI_TOP + i * 2, 1, i == sel_row ? ">" : " ");
            con_put(UI_TOP + i * 2, 3, config_labels[i]);
            ui_put_clip(UI_TOP + i * 2, 15, 64, i ? api_key : server_url);
        }
        ui_footer("Up/Down: choose   ENTER: edit   BREAK: back");
        key = con_getkey();
        if (key == KEY_BREAK || key == 'q' || key == 'Q')
            return;
        if (key == KEY_UP || key == KEY_DOWN) {
            sel_row ^= 1;
            continue;
        }
        if (key != KEY_ENTER)
            continue;
        ui_status("ENTER: save   BREAK: cancel   Left: delete   SHIFT+Left: clear");
        if (field_edit(sel_row ? api_key : server_url, sel_row ? KEY_MAX : URL_MAX,
                       UI_TOP + sel_row * 2, 15, 64)) {
            ui_status_wait(settings_save() ? "Saved. Press any key." : "Could not save to the FujiNet. Press any key.");
        }
    }
}

/* ---- main menu ---- */

static const char *const menu_labels[] = {
    "1. List Posts", "2. New Post", "3. Edit Post", "4. Toggle Publish",
    "5. Delete Post", "6. Stats", "7. Network Status", "8. Configuration", "Q. Quit"
};
#define MENU_N 9

static const char *menu_row(uint16_t i, void *ctx)
{
    (void) ctx;
    return menu_labels[i];
}

/* Returns the chosen item's key ('1'..'8', 'Q'). */
static char main_menu(uint8_t *last)
{
    list_t l;
    int key;
    ui_frame("MAIN MENU", "Q: Quit");
    l.row = UI_TOP + 1; l.col = 20; l.width = 40; l.height = MENU_N;
    l.count = MENU_N; l.sel = *last; l.top = 0;
    l.item = menu_row; l.ctx = 0; l.inactive = 0;
    list_draw(&l);
    con_put(19, 1, "Server:");
    ui_put_clip(19, 9, 70, server_url);
    ui_footer("Up/Down + ENTER, or 1-8 / Q");
    for (;;) {
        key = con_getkey();
        if (key == KEY_ENTER) {
            *last = l.sel;
            return menu_labels[l.sel][0];
        }
        if (key == KEY_BREAK || key == 'q' || key == 'Q')
            return 'Q';
        if (key >= '1' && key <= '8') {
            *last = key - '1';
            return key;
        }
        list_key_draw(&l, key);
    }
}

int main(void)
{
    uint8_t last = 0;

    trs80_nio_init();
    ui_frame("", 0);
    ui_status("Reading settings from the FujiNet...");
    if (!settings_load())
        ui_status_wait("FujiNet not answering: using default settings. Press any key.");

    for (;;) {
        switch (main_menu(&last)) {
        case '1': list_posts();     break;
        case '7': network_status(); break;
        case '8': configuration();  break;
        case 'Q': con_clear(); return 0;
        default:  ui_status_wait("Not on the Model 4P yet. Press any key."); break;
        }
    }
}
