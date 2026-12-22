/* test_settings.c -- settings_load over nio_net.c, against fake/fn_raw_fake.c: when the FujiNet does
 * not answer the first read, the second is not tried (each would wait for the whole timeout). */
#include "fujinet-nio.h"
#include "net.h"
#include "settings.h"
#include "fn_raw_fake.h"
#include "tap.h"

#define DEFAULT_URL "http://fujiblogger.example.com"

/* A FileDevice Read reply holding value */
static void appkey_reply(const char *value)
{
    uint8_t r[10 + 64];
    uint16_t n = (uint16_t)strlen(value);
    memset(r, 0, sizeof(r));
    r[0] = 1;
    r[8] = (uint8_t)n;
    memcpy(r + 10, value, n);
    fake_reply(FN_OK, 0, r, (uint16_t)(10 + n));
}

static void test_no_fujinet(void)
{
    fake_reset();
    fake_reply(FN_ERR_TIMEOUT, 0, 0, 0);
    fake_reply(FN_ERR_TIMEOUT, 0, 0, 0);
    settings_load();
    CHECK_INT(fake_calls, 1);
    CHECK_STR(server_url, DEFAULT_URL);
    CHECK_STR(api_key, "");
}

static void test_url_missing(void)
{
    fake_reset();
    fake_reply(FN_OK, 2, 0, 0);                    /* NotFound: the FujiNet answered */
    appkey_reply("k123");
    settings_load();
    CHECK_INT(fake_calls, 2);
    CHECK_STR(server_url, DEFAULT_URL);
    CHECK_STR(api_key, "k123");
}

static void test_both(void)
{
    fake_reset();
    appkey_reply("http://h:8000");
    appkey_reply("abc");
    settings_load();
    CHECK_INT(fake_calls, 2);
    CHECK_STR(server_url, "http://h:8000");
    CHECK_STR(api_key, "abc");
}

int main(void)
{
    test_no_fujinet();
    test_url_missing();
    test_both();
    TAP_SUMMARY();
}
