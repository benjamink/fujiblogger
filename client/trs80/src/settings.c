/* settings.c -- see settings.h. The Apple II client keeps the same two values in AppKeys 0 and 1. */
#include <string.h>
#include "fujinet-nio.h"
#include "settings.h"

#define NS "fujiblogger"

char server_url[URL_MAX + 1] = "http://fujiblogger.example.com";
char api_key[KEY_MAX + 1];

static uint8_t io_buf[192];
static fn_appstore_io_t io = { io_buf, sizeof(io_buf) };

/* Values are short (< 100 bytes), so one read and one write each. */
static uint8_t load(const char *key, char *dst, uint8_t max)
{
    static uint8_t tmp[URL_MAX + 1];
    fn_appstore_read_t r;
    if (fn_appstore_read(&io, NS, key, 0, tmp, max, &r) != FN_OK)
        return 0;
    if ((r.flags & FN_APPSTORE_READ_EXISTS) && r.bytes_read) {
        memcpy(dst, tmp, r.bytes_read);
        dst[r.bytes_read] = 0;
    }
    return 1;
}

static uint8_t save(const char *key, const char *src)
{
    fn_appstore_write_t w;
    fn_appstore_delete_t d;
    /* Writes are offset writes: delete first so a shorter value does not keep the old tail. */
    (void) fn_appstore_delete(&io, NS, key, &d);
    return fn_appstore_write(&io, NS, key, 0, (const uint8_t *) src, strlen(src), &w) == FN_OK;
}

uint8_t settings_load(void)
{
    return load("url", server_url, URL_MAX) && load("apikey", api_key, KEY_MAX);
}

uint8_t settings_save(void)
{
    return save("url", server_url) && save("apikey", api_key);
}
