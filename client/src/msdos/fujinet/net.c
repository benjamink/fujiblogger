/*
  net.h for a FujiNet with fujinet-firmware's RS-232 build, through its FUJINET.SYS on INT F5h
  (FujiNetWIFI/fujinet-msdos), with fujinet-lib's calls. The Model 4's is model4/fujinet/net.c.

  The firmware reports HTTP errors as its own status codes (lib/network-protocol/HTTP.cpp,
  fserror_to_error). It sends a request when its status is first asked for. But a PUT whose body was
  simply written is held until network_close, its reply lost (_putBodyInDataMode there), so the
  body goes in the channel's "set data" mode, and back in "body" mode the status sends it.

  The driver answers "complete" or "error", the same for a FujiNet that refused and one that is not
  there. The time tells them apart (driver_gave_up). Once the FujiNet did not answer, nothing more
  is sent until net_open: each call would wait as long again.
*/

#include <stdint.h>
#include <string.h>
#include <fujinet-fuji.h>
#include <fujinet-network.h>
#include "driver.h"
#include "net.h"

#define DEVSPEC_MAX 200         /* "N:" and app.c's longest URL */
#define READ_MAX    512

#define DAY_TICKS   0x1800B0UL
#define GIVE_UP     728         /* 40 s: a little under the driver's three waits of 15 s */

static char spec[DEVSPEC_MAX];
static uint8_t is_put;
static uint8_t parsed;
static uint8_t silent;          /* the FujiNet did not answer */
static uint32_t started;

uint8_t driver_gave_up(uint32_t start, uint32_t now)
{
    if (now < start)
        now += DAY_TICKS;
    return now - start >= GIVE_UP;
}

static void begin(void)
{
    started = bios_ticks();
}

/* The outcome of the call after begin(): ok, or 0 having noted whether the FujiNet answered */
static uint8_t done(uint8_t ok)
{
    if (!ok && driver_gave_up(started, bios_ticks()))
        silent = 1;
    return ok;
}

void net_init(void)
{
    silent = driver_state == DRIVER_SILENT;
}

/* A firmware status byte as a net.h result */
static uint8_t from_status(uint8_t err)
{
    switch (err) {
    case NETWORK_SUCCESS:
    case NETWORK_ERROR_END_OF_FILE:
        return NET_OK;
    case 212: return NET_BADKEY;        /* 401, 402, 403, 407 */
    case 170: return NET_NOTFOUND;      /* 404, 410 */
    case 207: return NET_NOREPLY;       /* no connection */
    default:  return NET_FAILED;
    }
}

/* The channel's status byte in *err; 0 when the FujiNet did not give it */
static uint8_t get_status(uint8_t *err)
{
    uint16_t avail;
    uint8_t conn;

    if (silent)
        return 0;
    begin();
    return done(network_status(spec, &avail, &conn, err) == FN_ERR_OK);
}

/* What the channel's writes and reads are: the request's body, or the reply */
static uint8_t set_mode(uint8_t mode)
{
    if (silent)
        return 0;
    begin();
    return done(network_http_set_mode(spec, mode) == FN_ERR_OK);
}

uint8_t net_open(uint8_t method, const char *url, uint16_t body_len)
{
    uint8_t err, r;

    (void) body_len;
    if (strlen(url) + 3 > DEVSPEC_MAX)
        return NET_FAILED;
    strcpy(spec, "N:");
    strcat(spec, url);
    is_put = method == NET_PUT;
    parsed = 0;
    silent = 0;
    begin();
    if (done(network_open(spec, is_put ? OPEN_MODE_HTTP_PUT : OPEN_MODE_HTTP_GET, OPEN_TRANS_NONE) == FN_ERR_OK)) {
        if (!is_put || set_mode(HTTP_CHAN_MODE_POST_SET_DATA))
            return NET_OK;
        r = silent ? NET_NOFUJINET : NET_FAILED;
        net_close();
        return r;
    }
    /* The FujiNet refused (a bad URL), or is not there */
    if (!get_status(&err))
        return NET_NOFUJINET;
    r = from_status(err);
    net_close();
    return r == NET_OK ? NET_FAILED : r;
}

uint8_t net_write(const uint8_t *data, uint16_t len)
{
    if (silent)
        return NET_NOFUJINET;
    begin();
    if (done(network_write(spec, data, len) == FN_ERR_OK))
        return NET_OK;
    return silent ? NET_NOFUJINET : NET_FAILED;
}

uint8_t net_result(void)
{
    uint8_t err;

    if (is_put && !set_mode(HTTP_CHAN_MODE_BODY))
        return silent ? NET_NOFUJINET : NET_FAILED;
    if (!get_status(&err))
        return NET_NOFUJINET;
    return from_status(err);
}

int16_t net_json(const char *pointer, char *buf, uint16_t cap)
{
    int16_t n;

    buf[0] = 0;
    if (silent)
        return -1;
    if (!parsed) {
        begin();
        if (!done(network_json_parse(spec) == FN_ERR_OK))
            return -1;
        parsed = 1;
    }
    begin();
    n = network_json_query(spec, pointer, buf);
    if (!done(n >= 0)) {
        buf[0] = 0;
        return -1;
    }
    if ((uint16_t) n >= cap)
        n = cap - 1;
    buf[n] = 0;
    return n;
}

int16_t net_read(uint8_t *buf, uint16_t cap)
{
    uint16_t total = 0, want;
    int16_t n;
    uint8_t err;

    while (total < cap) {
        if (silent)
            return -1;
        want = cap - total;
        if (want > READ_MAX) want = READ_MAX;
        begin();
        n = network_read(spec, buf + total, want);
        if (!done(n >= 0))
            return -1;
        total += n;
        if ((uint16_t) n < want) {
            /* The end of the response, or a read that failed: network_read returns the same for
             * both, and a post cut short here would be saved that way */
            done(0);
            if (!get_status(&err) || err != NETWORK_ERROR_END_OF_FILE)
                return -1;
            break;
        }
    }
    return total;
}

void net_close(void)
{
    if (silent)
        return;
    begin();
    done(network_close(spec) == FN_ERR_OK);
}

uint16_t net_appkey_read(uint16_t creator, uint8_t app, uint8_t key, char *dst, uint16_t max)
{
    static uint8_t tmp[MAX_APPKEY_LEN];
    uint16_t n = 0;

    dst[0] = 0;
    if (silent)
        return NET_APPKEY_NOFUJINET;
    fuji_set_appkey_details(creator, app, DEFAULT);
    begin();
    if (!done(fuji_read_appkey(key, &n, tmp)))
        return silent ? NET_APPKEY_NOFUJINET : 0;
    if (n > sizeof(tmp)) n = 0;
    if (n > max) n = max;
    memcpy(dst, tmp, n);
    dst[n] = 0;
    return strlen(dst);         /* a key written with its NUL is shorter than it says */
}

uint8_t net_appkey_write(uint16_t creator, uint8_t app, uint8_t key, const char *src)
{
    fuji_set_appkey_details(creator, app, DEFAULT);
    begin();
    return done(fuji_write_appkey(key, strlen(src), (uint8_t *) src));
}
