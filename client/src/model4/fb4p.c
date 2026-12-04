/* fb4p.c -- FujiBlogger for the TRS-80 Model 4/4P: main menu, post list and viewer, new posts, network
 * status, configuration.
 * Talks to the FujiBlogger server through a FujiNet (net.h: fujinet-nio or FujiNet's RS-232 firmware);
 * JSON fields are picked out by the FujiNet (JSON Pointer queries), as the Apple II client does. */
#include <string.h>
#include "ui.h"
#include "ui_widgets.h"
#include "net.h"
#include "settings.h"
#include "doc.h"
#include "editor.h"

#define MAX_POSTS 20
#define ID_LEN    36
#define TITLE_MAX 70

static char url[URL_MAX + 120];
static char val[NET_JSON_MIN];      /* one JSON query result */
static char sel[24];                /* a JSON Pointer */
static char line[CON_COLS + 1];
static char ids[MAX_POSTS][ID_LEN + 1];
static char titles[MAX_POSTS][TITLE_MAX + 1];
static uint8_t published[MAX_POSTS];
static uint8_t post_count;

#define SLICE      480              /* characters asked for per request (the server counts characters) */
#define APPEND     512              /* bytes sent per /append request */
#define VIEW_TOP   3                /* first text row */
#define VIEW_ROWS  18               /* rows 3-20 */
#define CAT_MAX    30

static uint8_t body_truncated;
static char new_title[TITLE_MAX + 1];
static char new_cat[CAT_MAX + 1];
static char new_id[ID_LEN + 1];      /* a post created by a save that did not finish */
static uint16_t new_saved;           /* how much of the text it has */
static uint16_t new_seq;             /* the next /append sequence number */
static char json[2 * (TITLE_MAX + CAT_MAX) + 80];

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

static const char *const result_text[] = {
    "", ": FujiNet not answering", ": no reply from the server", ": check the API key",
    ": not found on the server", ": the server reported an error"
};

/* "<what>: <why>" on the status row. */
static void report(const char *what, uint8_t result)
{
    strcpy(line, what);
    /* A refused HTTPS certificate looks the same as a server that never answered */
    if (result == NET_NOREPLY && !strncmp(server_url, "https:", 6))
        strcat(line, ": no reply (or HTTPS certificate refused)");
    else
        strcat(line, result_text[result]);
    ui_status(line);
}

/* GET path; when the server answers 2xx the request stays open for queries. */
static uint8_t get(const char *path, uint8_t with_key, const char *what)
{
    uint8_t r;
    mkurl(path, with_key);
    r = net_open(NET_GET, url, 0);
    if (r == NET_OK) {
        r = net_result();
        if (r == NET_OK)
            return 1;
        net_close();
    }
    report(what, r);
    return 0;
}

/* PUT path (with the key), the body a then b; when the server answers 2xx the request stays open
 * for queries. */
static uint8_t put(const char *path, const uint8_t *a, uint16_t an, const uint8_t *b, uint16_t bn,
                   const char *what)
{
    uint8_t r;
    mkurl(path, 1);
    r = net_open(NET_PUT, url, an + bn);
    if (r != NET_OK) {
        report(what, r);
        return 0;
    }
    r = net_write(a, an);
    if (r == NET_OK && bn)
        r = net_write(b, bn);
    if (r == NET_OK)
        r = net_result();
    if (r == NET_OK)
        return 1;
    net_close();
    report(what, r);
    return 0;
}

/* JSON Pointer query on the open response; the value (empty if missing) is in val. */
static uint8_t query(const char *pointer)
{
    return net_json(pointer, val, sizeof(val)) >= 0;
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

/* ---- post viewer ---- */

#define CONT(c) (((c) & 0xC0) == 0x80)

/* Fetches post `id`'s Markdown into doc, SLICE characters a request (/api/posts/<id>/body?offset=&len=),
 * as the Apple II client does: a slice shorter than asked for is the last. */
static uint8_t fetch_body(const char *id)
{
    uint16_t chars = 0, got, n, i;
    int16_t r;
    char *p;

    doc_len = 0;
    body_truncated = 0;
    for (;;) {
        /* the path is built in line; get() copies it into url before it can use line for a message */
        strcpy(line, "/api/posts/");
        strcat(line, id);
        strcat(line, "/body?offset=");
        p = line + strlen(line);
        p = ui_dec(p, chars);
        strcpy(p, "&len=");
        p = ui_dec(p + 5, SLICE);
        *p = 0;
        if (!get(line, 0, "Could not load the post"))
            return 0;
        r = net_read(doc + doc_len, DOC_MAX - doc_len);
        net_close();
        if (r < 0) {
            ui_status("Could not read the post");
            return 0;
        }
        got = r;
        for (n = 0, i = doc_len; i < doc_len + got; i++)
            if (!CONT(doc[i]))
                n++;
        doc_len += got;
        chars += n;
        if (doc_len == DOC_MAX) {
            body_truncated = 1;
            break;
        }
        if (n < SLICE)
            break;
    }
    return 1;
}

static void view_draw(uint16_t top)
{
    uint8_t r;
    char *p;
    uint16_t last;

    for (r = 0; r < VIEW_ROWS; r++) {
        if (top + r < doc_lines)
            doc_text(top + r, line);
        else {
            memset(line, ' ', DOC_WIDTH);
            line[DOC_WIDTH] = 0;
        }
        ui_text(VIEW_TOP + r, 1, line);
    }
    last = top + VIEW_ROWS;
    if (last > doc_lines)
        last = doc_lines;
    p = line;
    strcpy(p, "Lines ");
    p = ui_dec(p + 6, top + 1);
    *p++ = '-';
    p = ui_dec(p, last);
    strcpy(p, " of ");
    p = ui_dec(p + 4, doc_lines);
    *p = 0;
    if (body_truncated)
        strcat(line, "   (only the first 8K is shown)");
    ui_status(line);
}

/* Shows post i of the list (title from the list, Markdown from the server) until BREAK. */
static void view_post(uint8_t i)
{
    uint16_t top = 0, max_top;
    int key;

    ui_frame("VIEW POST", "BREAK: Back");
    ui_put_clip(2, 1, DOC_WIDTH, titles[i]);
    ui_status("Loading the post...");
    if (!fetch_body(ids[i])) {
        con_getkey();
        return;
    }
    if (doc_len == 0) {
        ui_status("This post has no text.");
        con_getkey();
        return;
    }
    doc_wrap_all();
    if (doc_lines > 1 && doc_line[doc_lines - 1] == doc_len)
        doc_lines--;                               /* the empty line after a final newline */
    max_top = doc_lines > VIEW_ROWS ? doc_lines - VIEW_ROWS : 0;
    ui_footer("Up/Down: scroll   SHIFT+Up/Down: page   BREAK: back");
    for (;;) {
        view_draw(top);
        for (;;) {
            key = con_getkey();
            if (key == KEY_BREAK || key == 'q' || key == 'Q')
                return;
            if (key == KEY_DOWN && top < max_top) { top++; break; }
            if (key == KEY_UP && top > 0) { top--; break; }
            if (key == KEY_SDOWN && top < max_top) {
                top = top + VIEW_ROWS - 1 < max_top ? top + VIEW_ROWS - 1 : max_top;
                break;
            }
            if (key == KEY_SUP && top > 0) {
                top = top > VIEW_ROWS - 1 ? top - (VIEW_ROWS - 1) : 0;
                break;
            }
        }
    }
}

static void list_draw_all(list_t *l)
{
    char *p;
    ui_frame("POSTS", "BREAK: Back");
    p = ui_dec(line, post_count);
    strcpy(p, post_count == 1 ? " post   (* = published)" : " posts   (* = published)");
    con_put(UI_TOP - 1, 1, line);
    ui_footer("Up/Down: move   SHIFT+Up/Down: page   ENTER: read   BREAK: back");
    if (post_count == 0) {
        ui_status("No posts yet.");
        return;
    }
    ui_status("");
    list_draw(l);
}

static void list_posts(void)
{
    list_t l;
    int key;

    ui_frame("POSTS", "BREAK: Back");
    ui_status("Loading posts...");
    if (!load_posts()) {
        con_getkey();
        return;
    }
    l.row = UI_TOP; l.col = 1; l.width = 77; l.height = 17;
    l.count = post_count; l.sel = 0; l.top = 0;
    l.item = post_row; l.ctx = 0; l.inactive = 0;
    list_draw_all(&l);
    for (;;) {
        key = con_getkey();
        if (key == KEY_BREAK || key == 'q' || key == 'Q')
            return;
        if (!post_count)
            continue;
        if (key == KEY_ENTER) {
            view_post((uint8_t) l.sel);
            list_draw_all(&l);
            continue;
        }
        list_key_draw(&l, key);
    }
}

/* ---- new post ---- */

/* s into p as a JSON string's characters (only ASCII is typed on the 4); returns the end */
static char *json_str(char *p, const char *s)
{
    while (*s) {
        if (*s == '"' || *s == '\\')
            *p++ = '\\';
        *p++ = *s++;
    }
    return p;
}

/* The editor's F1: creates the post as a draft (PUT /api/posts, title and category, no text), then
 * sends the text APPEND bytes a request (PUT /api/posts/<id>/append, "<seq>\n<text>"), as the Apple II
 * client does. When a save stops part way, the draft keeps what arrived; the next F1 sends the rest
 * if the text before that point was not changed, and otherwise saves a new post. */
static uint8_t save_new(void)
{
    char *p;
    uint16_t n;

    if (new_id[0] && ed_changed_from < new_saved)
        new_id[0] = 0;
    if (!new_id[0]) {
        strcpy(json, "{\"title\":\"");
        p = json_str(json + strlen(json), new_title);
        strcpy(p, "\",\"markdown_body\":\"\",\"category\":\"");
        p = json_str(p + strlen(p), new_cat);
        strcpy(p, "\",\"published\":false}");
        if (!put("/api/posts", (uint8_t *) json, strlen(json), 0, 0, "Could not save"))
            return 0;
        query("/id");
        net_close();
        if (!val[0] || strlen(val) > ID_LEN) {
            ui_status("Could not save: the server sent no post id");
            return 0;
        }
        strcpy(new_id, val);
        new_saved = 0;
        new_seq = 0;
    }
    while (new_saved < doc_len) {
        n = doc_len - new_saved;
        if (n > APPEND)
            n = APPEND;
        strcpy(line, "/api/posts/");               /* put() copies the path before it uses line */
        strcat(line, new_id);
        strcat(line, "/append");
        p = ui_dec(json, new_seq);                 /* the "<seq>\n" prefix */
        *p++ = '\n';
        if (!put(line, (uint8_t *) json, p - json, doc + new_saved, n, "Saved in part; F1 sends the rest"))
            return 0;
        net_close();
        new_saved += n;
        new_seq++;
        ed_changed_from = DOC_ALL;                 /* later edits are measured against what was sent */
    }
    new_id[0] = 0;
    ui_status_wait("Saved as a draft. Press any key.");
    return 1;
}

static void new_post(void)
{
    ui_frame("NEW POST", "BREAK: Back");
    con_put(UI_TOP, 2, "Title:");
    con_put(UI_TOP + 2, 2, "Category:");
    ui_footer("ENTER: next   BREAK: cancel   Left: delete   SHIFT+Left: clear");
    new_title[0] = 0;
    new_cat[0] = 0;
    for (;;) {
        if (!field_edit(new_title, TITLE_MAX, UI_TOP, 13, 66))
            return;
        if (new_title[0])
            break;
        ui_status("A post needs a title.");
    }
    ui_status("");
    if (!field_edit(new_cat, CAT_MAX, UI_TOP + 2, 13, 40))
        return;
    doc_len = 0;
    new_id[0] = 0;
    editor(new_title, save_new);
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

    net_init();
    ui_frame("", 0);
    ui_status("Reading settings from the FujiNet...");
    settings_load();

    for (;;) {
        switch (main_menu(&last)) {
        case '1': list_posts();     break;
        case '2': new_post();       break;
        case '7': network_status(); break;
        case '8': configuration();  break;
        case 'Q': con_clear(); return 0;
        default:  ui_status_wait("Not on the Model 4P yet. Press any key."); break;
        }
    }
}
