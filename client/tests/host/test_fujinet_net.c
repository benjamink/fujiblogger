/* test_fujinet_net.c -- msdos/fujinet/net.c against fake/fn_lib_fake.c: HTTP results from the
 * firmware's status codes, the modes a PUT goes through, reads that stop short, and a FujiNet that
 * does not answer (45 s a call) asked only once. */
#include "net.h"
#include "settings.h"
#include "driver.h"
#include "fn_lib_fake.h"
#include "tap.h"

#define OK(value) fake_answer(1, value, "", 0)
#define REFUSED() fake_answer(0, 0, "", 0)
#define TIMEOUT() fake_answer(0, 0, "", 45)

static char buf[1200];

static void test_gave_up(void)
{
    CHECK(!driver_gave_up(100, 100 + 18 * 20));       /* a refusal after 20 s */
    CHECK(driver_gave_up(100, 100 + 18 * 45));
    CHECK(driver_gave_up(0x1800B0UL - 10, 800));      /* over midnight */
    CHECK(!driver_gave_up(0x1800B0UL - 10, 20));
}

static void test_get(void)
{
    static const int codes[][2] = { { 1, NET_OK }, { 136, NET_OK }, { 212, NET_BADKEY },
        { 170, NET_NOTFOUND }, { 207, NET_NOREPLY }, { 215, NET_FAILED } };
    unsigned i;
    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        fake_reset();
        OK(0);
        OK(codes[i][0]);
        CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_OK);
        CHECK_INT(net_result(), codes[i][1]);
        CHECK_STR(fake_log, "OS");
    }
    CHECK_STR(fake_spec, "N:http://h/x");
    CHECK_INT(fake_mode, 4);
}

static void test_longest_url(void)
{
    char url[256];
    memset(url, 'a', sizeof(url));
    url[182] = 0;                                     /* app.c's url[URL_MAX + 120], filled */
    fake_reset();
    OK(0);
    CHECK_INT(net_open(NET_GET, url, 0), NET_OK);
    CHECK_INT(strlen(fake_spec), 184);
}

static uint8_t put(void)
{
    uint8_t r = net_open(NET_PUT, "http://h/x", 2);
    if (r == NET_OK)
        r = net_write((const uint8_t *) "{}", 2);
    return r;
}

static void test_put(void)
{
    /* the body in "set data" mode, then "body" mode, where asking the status sends the request */
    fake_reset();
    OK(0); OK(0); OK(0); OK(0); OK(1); OK(0); fake_answer(1, 2, "id", 0); fake_answer(1, 1, "t", 0);
    CHECK_INT(put(), NET_OK);
    CHECK_INT(fake_mode, 8);
    CHECK_INT(net_result(), NET_OK);
    CHECK_INT(net_json("/id", buf, sizeof(buf)), 2);
    CHECK_STR(buf, "id");
    CHECK_INT(net_json("/title", buf, sizeof(buf)), 1);
    CHECK_STR(fake_log, "O4W0SPQQ");
    fake_reset();
    OK(0); OK(0); OK(0); OK(0); OK(212);
    put();
    CHECK_INT(net_result(), NET_BADKEY);
    fake_reset();
    OK(0); REFUSED(); OK(0);
    CHECK_INT(put(), NET_FAILED);
    CHECK_STR(fake_log, "O4C");
}

static void test_open_refused(void)
{
    fake_reset();
    REFUSED(); OK(165); OK(0);
    CHECK_INT(net_open(NET_GET, "nonsense", 0), NET_FAILED);
    CHECK_STR(fake_log, "OSC");
}

static void test_silent(void)
{
    fake_reset();
    TIMEOUT();
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_NOFUJINET);
    CHECK_STR(fake_log, "O");
    /* stops answering during a request: the close is not sent */
    fake_reset();
    OK(0); TIMEOUT();
    net_open(NET_GET, "http://h/x", 0);
    CHECK_INT(net_result(), NET_NOFUJINET);
    net_close();
    CHECK_STR(fake_log, "OS");
    fake_reset();
    OK(0); OK(0); OK(0); TIMEOUT();
    CHECK_INT(put(), NET_OK);
    CHECK_INT(net_result(), NET_NOFUJINET);
    CHECK_STR(fake_log, "O4W0");
}

static void test_read(void)
{
    fake_reset();
    OK(0); OK(512); OK(100); OK(136);
    net_open(NET_GET, "http://h/x", 0);
    CHECK_INT(net_read((uint8_t *) buf, 1000), 612);
    CHECK_STR(fake_log, "ORRS");
    /* a read that failed part way is not the end of the text */
    fake_reset();
    OK(0); OK(512); OK(0); OK(1);
    net_open(NET_GET, "http://h/x", 0);
    CHECK_INT(net_read((uint8_t *) buf, 1000), -1);
    /* filled to the brim: nothing more is asked */
    fake_reset();
    OK(0); OK(512); OK(88);
    net_open(NET_GET, "http://h/x", 0);
    CHECK_INT(net_read((uint8_t *) buf, 600), 600);
    CHECK_STR(fake_log, "ORR");
}

static void test_settings(void)
{
    /* the driver's FujiNet was not answering at start-up: not asked again */
    fake_reset();
    driver_state = DRIVER_SILENT;
    net_init();
    settings_load();
    CHECK_STR(fake_log, "");
    /* it stops answering later: the second key is not asked for */
    fake_reset();
    net_init();
    TIMEOUT();
    settings_load();
    CHECK_STR(fake_log, "a");
    /* no SD card: refused, both keys tried, the default kept */
    fake_reset();
    net_init();
    REFUSED(); REFUSED();
    settings_load();
    CHECK_STR(fake_log, "aa");
    CHECK_STR(server_url, "http://fujiblogger.example.com");
    fake_reset();
    net_init();
    fake_answer(1, 13, "http://h:8000", 0);
    fake_answer(1, 3, "abc", 0);
    settings_load();
    CHECK_STR(server_url, "http://h:8000");
    CHECK_STR(api_key, "abc");
}

int main(void)
{
    test_gave_up();
    test_get();
    test_longest_url();
    test_put();
    test_open_refused();
    test_silent();
    test_read();
    test_settings();
    TAP_SUMMARY();
}
