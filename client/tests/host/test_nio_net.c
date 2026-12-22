/* test_nio_net.c -- nio_net.c's NetworkDevice requests and result mapping, against fake/fn_raw_fake.c. */
#include "fujinet-nio.h"
#include "net.h"
#include "fn_raw_fake.h"
#include "tap.h"

#define DEV_NET   0xFD
#define CMD_OPEN  0x01
#define CMD_READ  0x02
#define CMD_WRITE 0x03
#define CMD_CLOSE 0x04
#define CMD_INFO  0x05
#define CMD_XLATE 0x07
#define ST_BUSY   3
#define DEV_FILE  0xFE
#define CMD_FILE_READ 0x03

/* Body bytes per Write: nio_net.c's default, or the -DNIO_CHUNK a build gives it */
#ifndef NIO_CHUNK
#define NIO_CHUNK 512
#endif

static const uint8_t open_ok[6] = { 1, 0, 0, 0, 0x34, 0x12 };    /* handle 0x1234 */

/* Open a GET (handle 0x1234), then forget its request */
static void opened(void)
{
    fake_reset();
    fake_reply(FN_OK, 0, open_ok, sizeof(open_ok));
    net_open(NET_GET, "http://h/x", 0);
    fake_reset();
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static void test_open_bytes(void)
{
    static const uint8_t want[] = {
        0x01, 0x03, 0x0A, 0x0A, 0x00, 'h', 't', 't', 'p', ':', '/', '/', 'h', '/', 'x',
        0x00, 0x00, 0x2C, 0x01, 0x00, 0x00, 0x00, 0x00
    };
    fake_reset();
    fake_reply(FN_OK, 0, open_ok, sizeof(open_ok));
    CHECK_INT(net_open(NET_PUT, "http://h/x", 300), NET_OK);
    CHECK_INT(fake_calls, 1);
    CHECK_INT(fake_reqs[0].device, DEV_NET);
    CHECK_INT(fake_reqs[0].command, CMD_OPEN);
    CHECK_INT(fake_reqs[0].len, sizeof(want));
    CHECK(memcmp(fake_reqs[0].data, want, sizeof(want)) == 0);

    fake_reply(FN_OK, 0, 0, 0);
    net_close();
    CHECK_INT(fake_calls, 2);
    CHECK_INT(fake_reqs[1].command, CMD_CLOSE);
    CHECK_INT(fake_reqs[1].len, 3);
    CHECK_INT(fake_reqs[1].data[0], 1);
    CHECK_INT(le16(fake_reqs[1].data + 1), 0x1234);
}

/* A Write reply: writtenLen at bytes 10-11 */
static void write_reply(uint16_t n)
{
    uint8_t r[12];
    memset(r, 0, sizeof(r));
    r[10] = n & 255; r[11] = n >> 8;
    fake_reply(FN_OK, 0, r, sizeof(r));
}

static void test_write_chunks(void)
{
    static uint8_t body[1100];
    static const uint16_t offs[3] = { 0, NIO_CHUNK, 2 * NIO_CHUNK },
        lens[3] = { NIO_CHUNK, NIO_CHUNK, sizeof(body) - 2 * NIO_CHUNK };
    uint16_t i;
    int k;
    for (i = 0; i < sizeof(body); i++)
        body[i] = (uint8_t)(i * 7);
    opened();
    write_reply(lens[0]); write_reply(lens[1]); write_reply(lens[2]);
    CHECK_INT(net_write(body, sizeof(body)), NET_OK);
    CHECK_INT(fake_calls, 3);
    for (k = 0; k < 3; k++) {
        const uint8_t *p = fake_reqs[k].data;
        CHECK_INT(fake_reqs[k].command, CMD_WRITE);
        CHECK_INT(p[0], 1);
        CHECK_INT(le16(p + 1), 0x1234);
        CHECK_INT(le16(p + 3), offs[k]);
        CHECK_INT(le16(p + 5), 0);
        CHECK_INT(le16(p + 7), lens[k]);
        CHECK_INT(fake_reqs[k].len, 9 + lens[k]);
        CHECK(memcmp(p + 9, body + offs[k], lens[k]) == 0);
    }
}

/* An Info reply: flags at byte 1, HTTP status at bytes 6-7 */
static uint8_t result_for(uint8_t flags, uint16_t http)
{
    uint8_t r[8];
    memset(r, 0, sizeof(r));
    r[1] = flags;
    r[6] = http & 255; r[7] = http >> 8;
    opened();
    fake_reply(FN_OK, 0, r, sizeof(r));
    return net_result();
}

static void test_result_mapping(void)
{
    CHECK_INT(result_for(0x04, 200), NET_OK);
    CHECK_INT(fake_reqs[0].command, CMD_INFO);
    CHECK_INT(fake_reqs[0].len, 3);
    CHECK_INT(result_for(0x04, 201), NET_OK);
    CHECK_INT(result_for(0x04, 401), NET_BADKEY);
    CHECK_INT(result_for(0x04, 403), NET_BADKEY);
    CHECK_INT(result_for(0x04, 404), NET_NOTFOUND);
    CHECK_INT(result_for(0x04, 500), NET_FAILED);
    CHECK_INT(result_for(0x00, 200), NET_NOREPLY);
}

static void test_transport_error(void)
{
    fake_reset();
    fake_reply(FN_ERR_TIMEOUT, 0, 0, 0);
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_NOFUJINET);
    CHECK_INT(fake_calls, 1);
}

/* Once the FujiNet did not answer, the rest of the request is not sent: each call would wait again */
static void test_no_call_after_link_failure(void)
{
    char buf[NET_JSON_MIN];
    fake_reset();
    fake_reply(FN_ERR_TIMEOUT, 0, 0, 0);
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_NOFUJINET);
    CHECK_INT(net_result(), NET_NOFUJINET);
    CHECK_INT(net_json("/id", buf, sizeof(buf)), -1);
    net_close();
    CHECK_INT(fake_calls, 1);
    /* the next request tries again */
    fake_reply(FN_OK, 0, open_ok, sizeof(open_ok));
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_OK);
    CHECK_INT(fake_calls, 2);
}

/* A FileDevice Read reply: version 1, offset 0, the length at bytes 8-9, then the data */
static void appkey_reply(const char *value)
{
    uint8_t r[10 + 64];
    uint16_t n = (uint16_t)strlen(value);
    memset(r, 0, sizeof(r));
    r[0] = 1;
    r[1] = 1;                       /* eof */
    r[8] = n & 255; r[9] = n >> 8;
    memcpy(r + 10, value, n);
    fake_reply(FN_OK, 0, r, (uint16_t)(10 + n));
}

static void test_appkey_read(void)
{
    /* as fujinet-nio-lib's fuji_read_appkey builds it: the 31-byte URI, offset 0, 64 bytes */
    static const char uri[] = "persist:///FujiNet/bee50101.key";
    char dst[65];
    fake_reset();
    appkey_reply("http://blog");
    CHECK_INT(net_appkey_read(0xBEE5, 1, 1, dst, 63), 11);
    CHECK_STR(dst, "http://blog");
    CHECK_INT(fake_calls, 1);
    CHECK_INT(fake_reqs[0].device, DEV_FILE);
    CHECK_INT(fake_reqs[0].command, CMD_FILE_READ);
    CHECK_INT(fake_reqs[0].len, 40);
    CHECK_INT(fake_reqs[0].data[0], 1);
    CHECK_INT(le16(fake_reqs[0].data + 1), 31);
    CHECK(memcmp(fake_reqs[0].data + 3, uri, 31) == 0);
    CHECK_INT(le16(fake_reqs[0].data + 34), 0);
    CHECK_INT(le16(fake_reqs[0].data + 36), 0);
    CHECK_INT(le16(fake_reqs[0].data + 38), 64);

    /* cut to max */
    fake_reset();
    appkey_reply("0123456789");
    CHECK_INT(net_appkey_read(0xBEE5, 1, 1, dst, 4), 4);
    CHECK_STR(dst, "0123");

    /* a missing key: the FujiNet answers NotFound */
    fake_reset();
    fake_reply(FN_OK, 2, 0, 0);
    strcpy(dst, "old");
    CHECK_INT(net_appkey_read(0xBEE5, 1, 0, dst, 63), 0);
    CHECK_STR(dst, "");

    /* nothing answers */
    fake_reset();
    fake_reply(FN_ERR_TIMEOUT, 0, 0, 0);
    strcpy(dst, "old");
    CHECK_INT(net_appkey_read(0xBEE5, 1, 0, dst, 63), NET_APPKEY_NOFUJINET);
    CHECK_STR(dst, "");
    CHECK_INT(fake_calls, 1);
}

#ifdef FAKE_LINK_LOST
/* DOS FUJINET.SYS: an IOError is the FujiNet not answering only when the driver lost the link */
static void test_link_lost(void)
{
    fake_reset();
    fake_link_lost = 1;
    fake_reply(FN_OK, 5, 0, 0);
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_NOFUJINET);
    fake_reset();
    fake_link_lost = 0;
    fake_reply(FN_OK, 5, 0, 0);
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_FAILED);
}

static void test_appkey_link_lost(void)
{
    char dst[65];
    fake_reset();
    fake_link_lost = 1;
    fake_reply(FN_OK, 5, 0, 0);
    CHECK_INT(net_appkey_read(0xBEE5, 1, 0, dst, 63), NET_APPKEY_NOFUJINET);
    fake_reset();
    fake_link_lost = 0;
    fake_reply(FN_OK, 5, 0, 0);
    CHECK_INT(net_appkey_read(0xBEE5, 1, 0, dst, 63), 0);
}
#endif

static void test_busy_retry(void)
{
    fake_reset();
    fake_reply(FN_OK, ST_BUSY, 0, 0);
    fake_reply(FN_OK, ST_BUSY, 0, 0);
    fake_reply(FN_OK, 0, open_ok, sizeof(open_ok));
    CHECK_INT(net_open(NET_GET, "http://h/x", 0), NET_OK);
    CHECK_INT(fake_calls, 3);
}

static void test_json(void)
{
    static const uint8_t xlate[] = { 0x01, 0x34, 0x12, 0x01, 0x00, 0x08, 0x00,
                                     '/', '0', '/', 't', 'i', 't', 'l', 'e' };
    uint8_t r[14];
    char buf[256];
    opened();
    fake_reply(FN_OK, 0, 0, 0);
    memset(r, 0, sizeof(r));
    r[1] = 1;                       /* eof */
    r[10] = 2;
    r[12] = 'H'; r[13] = 'i';
    fake_reply(FN_OK, 0, r, sizeof(r));
    CHECK_INT(net_json("/0/title", buf, sizeof(buf)), 2);
    CHECK_STR(buf, "Hi");
    CHECK_INT(fake_calls, 2);
    CHECK_INT(fake_reqs[0].command, CMD_XLATE);
    CHECK_INT(fake_reqs[0].len, sizeof(xlate));
    CHECK(memcmp(fake_reqs[0].data, xlate, sizeof(xlate)) == 0);
    CHECK_INT(fake_reqs[1].command, CMD_READ);
    CHECK_INT(fake_reqs[1].len, 9);
    CHECK_INT(le16(fake_reqs[1].data + 1), 0x1234);
    CHECK_INT(le16(fake_reqs[1].data + 3), 0);
    CHECK_INT(le16(fake_reqs[1].data + 7), 255);
}

int main(void)
{
    test_open_bytes();
    test_write_chunks();
    test_result_mapping();
    test_transport_error();
    test_no_call_after_link_failure();
    test_appkey_read();
#ifdef FAKE_LINK_LOST
    test_link_lost();
    test_appkey_link_lost();
#endif
    test_busy_retry();
    test_json();
    TAP_SUMMARY();
}
