/* app.c -- FujiBlogger: main menu, posts (list, read, write, edit, publish, delete), stats, network
 * status, configuration. The same on every machine; platform.h supplies the screen and keys.
 * Talks to the FujiBlogger server through a FujiNet (net.h: fujinet-nio or FujiNet's RS-232 firmware);
 * JSON fields are picked out by the FujiNet (JSON Pointer queries), as the Apple II client does. */
#include <string.h>
#include "app.h"
#include "ui.h"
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
static char line[SCR_COLS + 1];
static char ids[MAX_POSTS][ID_LEN + 1];
static char titles[MAX_POSTS][TITLE_MAX + 1];
static uint8_t published[MAX_POSTS];
static uint8_t post_count;

#define SLICE      480              /* characters asked for per request (the server counts characters) */
#define APPEND     512              /* bytes sent per /append request */
#define CAT_MAX    30

static uint8_t body_truncated;
/* The post being written: new (no id until the first save creates it) or edited */
static char post_title[TITLE_MAX + 1];
static char post_cat[CAT_MAX + 1];
static char post_id[ID_LEN + 1];
static uint8_t post_new;
static uint8_t sending;              /* a save stopped part way: the server has the first `sent` bytes */
static uint16_t sent;
static uint16_t seq;                 /* the next /append sequence number */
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

    for (r = 0; r < UI_ROWS; r++) {
        if (top + r < doc_lines)
            doc_text(top + r, line);
        else {
            memset(line, ' ', DOC_WIDTH);
            line[DOC_WIDTH] = 0;
        }
        ui_text(UI_TOP + r, 1, line);
    }
    last = top + UI_ROWS;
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

/* Shows post i of the list (title from the list, Markdown from the server) until K_BACK. */
static void view_post(uint8_t i)
{
    uint16_t top = 0, max_top;
    int key;

    ui_frame("VIEW POST", KN_BACK ": Back");
    ui_put_clip(UI_TOP - 1, 1, DOC_WIDTH, titles[i]);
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
    max_top = doc_lines > UI_ROWS ? doc_lines - UI_ROWS : 0;
    ui_footer("Up/Down: scroll   " KN_PAGE ": page   " KN_BACK ": back");
    for (;;) {
        view_draw(top);
        for (;;) {
            key = con_getkey();
            if (key == K_BACK || key == 'q' || key == 'Q')
                return;
            if (key == K_DOWN && top < max_top) { top++; break; }
            if (key == K_UP && top > 0) { top--; break; }
            if (key == K_PGDN && top < max_top) {
                top = top + UI_ROWS - 1 < max_top ? top + UI_ROWS - 1 : max_top;
                break;
            }
            if (key == K_PGUP && top > 0) {
                top = top > UI_ROWS - 1 ? top - (UI_ROWS - 1) : 0;
                break;
            }
        }
    }
}

/* ---- writing posts ---- */

/* s into p as a JSON string's characters; returns the end */
static char *json_str(char *p, const char *s)
{
    while (*s) {
        if (*s == '"' || *s == '\\')
            *p++ = '\\';
        *p++ = *s++;
    }
    return p;
}

/* The editor's K_SAVE. The title and category go first with no text: PUT /api/posts creates a new post (as
 * a draft), PUT /api/posts/<id> updates one and empties its text. Then the text goes APPEND bytes a
 * request (PUT /api/posts/<id>/append, "<seq>\n<text>"), as the Apple II client sends it. When a save
 * stops part way the server has the start of the text; the next K_SAVE sends the rest, or, if the text
 * before that point was changed, starts again. */
static uint8_t save_post(void)
{
    char *p;
    uint16_t n;

    if (sending && ed_changed_from < sent)
        sending = 0;
    if (!sending) {
        strcpy(json, "{\"title\":\"");
        p = json_str(json + strlen(json), post_title);
        strcpy(p, "\",\"markdown_body\":\"\",\"category\":\"");
        p = json_str(p + strlen(p), post_cat);
        strcpy(p, post_id[0] ? "\"}" : "\",\"published\":false}");
        strcpy(line, "/api/posts");
        if (post_id[0]) {
            strcat(line, "/");
            strcat(line, post_id);
        }
        if (!put(line, (uint8_t *) json, strlen(json), 0, 0, "Could not save"))
            return 0;
        query("/id");
        net_close();
        if (!post_id[0]) {
            if (!val[0] || strlen(val) > ID_LEN) {
                ui_status("Could not save: the server sent no post id");
                return 0;
            }
            strcpy(post_id, val);
        }
        sending = 1;
        sent = 0;
        seq = 0;
    }
    while (sent < doc_len) {
        n = doc_len - sent;
        if (n > APPEND)
            n = APPEND;
        strcpy(line, "/api/posts/");               /* put() copies the path before it uses line */
        strcat(line, post_id);
        strcat(line, "/append");
        p = ui_dec(json, seq);                     /* the "<seq>\n" prefix */
        *p++ = '\n';
        if (!put(line, (uint8_t *) json, p - json, doc + sent, n, "Saved in part; " KN_SAVE " sends the rest"))
            return 0;
        net_close();
        sent += n;
        seq++;
        ed_changed_from = DOC_ALL;                 /* later edits are measured against what was sent */
    }
    sending = 0;
    ui_status_wait(post_new ? "Saved as a draft. Press any key." : "Saved. Press any key.");
    return 1;
}

/* Title and category, then the editor. Returns 1 when the post was saved. */
static uint8_t write_post(const char *heading)
{
    static char was[TITLE_MAX + CAT_MAX + 2];
    uint8_t changed;

    strcpy(was, post_title);
    strcat(was, "\n");
    strcat(was, post_cat);
    ui_frame(heading, KN_BACK ": Back");
    con_put(UI_TOP, 2, "Title:");
    ui_put_clip(UI_TOP, 13, 66, post_title);
    con_put(UI_TOP + 2, 2, "Category:");
    ui_put_clip(UI_TOP + 2, 13, 40, post_cat);
    ui_footer(KN_OK ": next   " KN_BACK ": cancel   " KN_FIELD_BS ": delete   " KN_CLEARFIELD ": clear");
    for (;;) {
        if (!field_edit(post_title, TITLE_MAX, UI_TOP, 13, 66))
            return 0;
        if (post_title[0])
            break;
        ui_status("A post needs a title.");
    }
    ui_status("");
    if (!field_edit(post_cat, CAT_MAX, UI_TOP + 2, 13, 40))
        return 0;
    strcpy(json, post_title);                      /* did the title or category change? */
    strcat(json, "\n");
    strcat(json, post_cat);
    changed = strcmp(json, was) != 0;
    sending = 0;
    return editor(post_title, save_post, changed);
}

static void new_post(void)
{
    post_title[0] = 0;
    post_cat[0] = 0;
    post_id[0] = 0;
    post_new = 1;
    doc_len = 0;
    write_post("NEW POST");
}

/* Edits post i of the list; returns 1 when it was saved */
static uint8_t edit_post(uint8_t i)
{
    ui_frame("EDIT POST", KN_BACK ": Back");
    ui_put_clip(UI_TOP - 1, 1, DOC_WIDTH, titles[i]);
    ui_status("Loading the post...");
    strcpy(line, "/api/posts/");
    strcat(line, ids[i]);
    strcat(line, "/markdown");
    if (!get(line, 0, "Could not load the post")) {
        con_getkey();
        return 0;
    }
    query("/title");
    if (strlen(val) > TITLE_MAX) {
        net_close();
        ui_status_wait("Its title is too long to edit here. Press any key.");
        return 0;
    }
    strcpy(post_title, val);
    query("/category");
    net_close();
    if (strlen(val) > CAT_MAX) {
        ui_status_wait("Its category is too long to edit here. Press any key.");
        return 0;
    }
    strcpy(post_cat, val);
    if (!fetch_body(ids[i])) {
        con_getkey();
        return 0;
    }
    if (body_truncated) {
        ui_status_wait("It is over 8K: it can be read here, not edited. Press any key.");
        return 0;
    }
    strcpy(post_id, ids[i]);
    post_new = 0;
    return write_post("EDIT POST");
}

/* Publishes or unpublishes post i of the list */
static void toggle_publish(uint8_t i)
{
    strcpy(line, "/api/posts/");
    strcat(line, ids[i]);
    strcat(line, "/publish");
    strcpy(json, published[i] ? "{\"published\":false}" : "{\"published\":true}");
    ui_status(published[i] ? "Unpublishing..." : "Publishing...");
    if (!put(line, (uint8_t *) json, strlen(json), 0, 0, "Could not change it"))
        return;
    net_close();
    published[i] = !published[i];
    ui_status(published[i] ? "Published." : "Now a draft.");
}

/* Deletes post i of the list, once confirmed; returns 1 when it was deleted */
static uint8_t delete_post(uint8_t i)
{
    int key;
    strcpy(line, "Delete \"");
    strncat(line, titles[i], 50);
    strcat(line, "\"? Y/N");
    ui_status(line);
    key = con_getkey();
    if (key != 'y' && key != 'Y') {
        ui_status("");
        return 0;
    }
    strcpy(line, "/api/posts/");
    strcat(line, ids[i]);
    strcat(line, "/delete");
    ui_status("Deleting...");
    if (!put(line, (uint8_t *) "{}", 2, 0, 0, "Could not delete it"))
        return 0;
    net_close();
    return 1;
}

/* ---- the post list ---- */

static void list_draw_all(list_t *l, const char *footer)
{
    char *p;
    ui_frame("POSTS", KN_BACK ": Back");
    p = ui_dec(line, post_count);
    strcpy(p, post_count == 1 ? " post   (* = published)" : " posts   (* = published)");
    con_put(UI_TOP - 1, 1, line);
    ui_footer(footer);
    if (post_count == 0) {
        ui_status("No posts yet.");
        return;
    }
    ui_status("");
    list_draw(l);
}

/* The posts; K_OK does `action` (R read, E edit, P publish, D delete), the letters do the others */
static void list_posts(char action)
{
    static const char *const footers[] = {
        KN_OK ": read   E: edit   P: publish/unpublish   D: delete   " KN_BACK ": back",
        KN_OK ": edit   R: read   P: publish/unpublish   D: delete   " KN_BACK ": back",
        KN_OK ": publish/unpublish   R: read   E: edit   D: delete   " KN_BACK ": back",
        KN_OK ": delete   R: read   E: edit   P: publish/unpublish   " KN_BACK ": back"
    };
    const char *footer;
    list_t l;
    int key;
    uint8_t reload = 1;

    footer = footers[0];
    if (action == 'E') footer = footers[1];
    if (action == 'P') footer = footers[2];
    if (action == 'D') footer = footers[3];
    l.row = UI_TOP; l.col = 1; l.width = 77; l.height = UI_ROWS - 1;
    l.sel = 0; l.top = 0;
    l.item = post_row; l.ctx = 0; l.inactive = 0;
    for (;;) {
        if (reload) {
            ui_frame("POSTS", KN_BACK ": Back");
            ui_status("Loading posts...");
            if (!load_posts()) {
                con_getkey();
                return;
            }
            l.count = post_count;
            if (l.sel >= post_count)
                l.sel = post_count ? post_count - 1 : 0;
            if (l.top > l.sel)
                l.top = l.sel;
            reload = 0;
        }
        list_draw_all(&l, footer);
        for (;;) {
            key = con_getkey();
            if (key == K_BACK || key == 'q' || key == 'Q')
                return;
            if (!post_count)
                continue;
            if (key == K_OK)
                key = action;
            if (key >= 'a' && key <= 'z')
                key -= 32;
            if (key == 'R') {
                view_post((uint8_t) l.sel);
                break;
            }
            if (key == 'E') {
                reload = edit_post((uint8_t) l.sel);
                break;
            }
            if (key == 'P') {
                toggle_publish((uint8_t) l.sel);
                list_draw_row(&l, l.sel - l.top);
                continue;
            }
            if (key == 'D') {
                reload = delete_post((uint8_t) l.sel);
                if (reload)
                    break;
                continue;
            }
            list_key_draw(&l, key);
        }
    }
}

/* ---- stats ---- */

static uint16_t num(const char *pointer)
{
    uint16_t v = 0;
    const char *p;
    query(pointer);
    for (p = val; *p >= '0' && *p <= '9'; p++)
        v = v * 10 + (*p - '0');
    return v;
}

/* "<label><n>  ****" in line: a bar of n UI_BAR_CHARs, scaled so `most` fills `width` */
static void bar(const char *label, uint16_t n, uint16_t most, uint8_t width)
{
    char *p;
    uint16_t k;
    strcpy(line, label);
    p = line + strlen(line);
    p = ui_dec(p, n);                              /* the count as given, before any scaling */
    *p++ = ' ';
    *p++ = ' ';
    while (most > 2000) {                          /* keep n * width within 16 bits */
        n >>= 1;
        most >>= 1;
    }
    k = most ? n * width / most : 0;
    if (n && !k)
        k = 1;
    while (k--)
        *p++ = UI_BAR_CHAR;
    *p = 0;
}

static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";

static void stats(void)
{
    static uint16_t per_month[12];
    uint16_t most = 0, count, i;
    char *p;
    static char label[24];

    ui_frame("STATS", KN_BACK ": Back");
    ui_status("Loading...");
    if (!get("/api/stats", 0, "Could not load the stats")) {
        con_getkey();
        return;
    }
    p = line;
    strcpy(p, "Posts: ");
    p = ui_dec(p + 7, num("/total_posts"));
    strcpy(p, "   Categories: ");
    p = ui_dec(p + 15, num("/total_categories"));
    strcpy(p, "   Average size: ");
    p = ui_dec(p + 17, num("/avg_bytes"));
    strcpy(p, " bytes");
    ui_text(UI_TOP, 2, line);

    /* posts each month, left; categories, right */
    p = line;
    strcpy(p, "Posts in ");
    p = ui_dec(p + 9, num("/year"));
    *p = 0;
    ui_text(UI_TOP + 2, 2, line);
    for (i = 0; i < 12; i++) {
        strcpy(sel, "/posts_per_month/");
        *ui_dec(sel + 17, i) = 0;
        per_month[i] = num(sel);
        if (per_month[i] > most)
            most = per_month[i];
    }
    for (i = 0; i < 12; i++) {
        memcpy(label, months + i * 3, 3);
        strcpy(label + 3, " ");
        bar(label, per_month[i], most, 25);
        ui_text(UI_TOP + 3 + i, 2, line);
    }
    ui_text(UI_TOP + 2, 42, "Categories");
    most = 0;
    for (count = 0; count < UI_ROWS - 3; count++) {
        strcpy(sel, "/categories/");
        p = ui_dec(sel + 12, count);
        strcpy(p, "/count");
        i = num(sel);
        if (!i)
            break;
        if (i > most)
            most = i;
        strcpy(p, "/name");
        query(sel);
        val[15] = 0;
        strcpy(label, val);
        strcat(label, "               ");
        label[16] = 0;
        bar(label, i, most, 16);
        ui_text(UI_TOP + 3 + count, 42, line);
    }
    net_close();
    if (!count)
        ui_text(UI_TOP + 3, 42, "(none)");
    ui_footer(KN_BACK ": back");
    ui_status("");
    for (;;) {
        i = con_getkey();
        if (i == K_BACK || i == 'q' || i == 'Q')
            return;
    }
}

/* ---- network status ---- */

static void network_status(void)
{
    int key;
    for (;;) {
        ui_frame("NETWORK STATUS", KN_BACK ": Back");
        con_put(UI_TOP, 2, "Server URL:");
        ui_put_clip(UI_TOP, 15, 64, server_url);
        con_put(UI_TOP + 1, 2, "API key:");
        con_put(UI_TOP + 1, 15, api_key[0] ? "set" : "not set (posts cannot be listed or changed)");
        ui_footer("T: test the server   " KN_BACK ": back");
        key = con_getkey();
        if (key == K_BACK || key == 'q' || key == 'Q')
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
                ui_status_wait("Press any key.");
                continue;
            }
        }
        strcat(line, ". Press any key.");          /* after report()'s reason, which is still in line */
        ui_status_wait(line);
    }
}

/* ---- configuration ---- */

static const char *const config_labels[] = { "Server URL", "API key" };

static void configuration(void)
{
    uint8_t sel_row = 0, i;
    int key;
    for (;;) {
        ui_frame("CONFIGURATION", KN_BACK ": Back");
        for (i = 0; i < 2; i++) {
            con_put(UI_TOP + i * 2, 1, i == sel_row ? ">" : " ");
            con_put(UI_TOP + i * 2, 3, config_labels[i]);
            ui_put_clip(UI_TOP + i * 2, 15, 64, i ? api_key : server_url);
        }
        ui_footer("Up/Down: choose   " KN_OK ": edit   " KN_BACK ": back");
        key = con_getkey();
        if (key == K_BACK || key == 'q' || key == 'Q')
            return;
        if (key == K_UP || key == K_DOWN) {
            sel_row ^= 1;
            continue;
        }
        if (key != K_OK)
            continue;
        ui_status(KN_OK ": save   " KN_BACK ": cancel   " KN_FIELD_BS ": delete   " KN_CLEARFIELD ": clear");
        if (field_edit(sel_row ? api_key : server_url, sel_row ? KEYLEN_MAX : URL_MAX,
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
    con_put(UI_TOP + UI_ROWS - 2, 1, "Server:");
    ui_put_clip(UI_TOP + UI_ROWS - 2, 9, 70, server_url);
    ui_footer("Up/Down + " KN_OK ", or 1-8 / Q");
    for (;;) {
        key = con_getkey();
        if (key == K_OK) {
            *last = l.sel;
            return menu_labels[l.sel][0];
        }
        if (key == K_BACK || key == 'q' || key == 'Q')
            return 'Q';
        if (key >= '1' && key <= '8') {
            *last = key - '1';
            return key;
        }
        list_key_draw(&l, key);
    }
}

int app_run(void)
{
    uint8_t last = 0;

    net_init();
    ui_frame("", 0);
    ui_status("Reading settings from the FujiNet (up to a minute if it does not answer)...");
    settings_load();

    for (;;) {
        switch (main_menu(&last)) {
        case '1': list_posts('R');  break;
        case '2': new_post();       break;
        case '3': list_posts('E');  break;
        case '4': list_posts('P');  break;
        case '5': list_posts('D');  break;
        case '6': stats();          break;
        case '7': network_status(); break;
        case '8': configuration();  break;
        case 'Q': con_clear(); return 0;
        }
    }
}
