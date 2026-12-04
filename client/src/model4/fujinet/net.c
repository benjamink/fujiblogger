#ifdef __TRS80M4__

/*
  net.h for a FujiNet with the RS-232 firmware (fujinet-firmware's RS232
  build) on the 4's RS-232 port (19200 baud, 8N1), through fujinet-lib as the
  Model II port uses it: its FujiBus calls over SLIP, on the port routines in
  portio.c. As in fujinet-battleship and fujinet-fujitzee.

  The firmware reports HTTP errors as its own status codes
  (lib/network-protocol/HTTP.cpp, fserror_to_error): 401/402/403/407 are 212,
  404/410 170, a connection failure 207. A GET is sent when it is opened; a
  PUT when its status is asked for after the body was written.
*/

#include <stdint.h>
#include <string.h>
#include <fujinet-fuji.h>
#include <fujinet-network.h>
#include "../net.h"

#define DEVSPEC_MAX 140

static char spec[DEVSPEC_MAX];
static uint8_t parsed;

void net_init(void)
{
    /* fujinet-lib starts the port itself (PORT_INIT in fuji_bus_call_portio) */
}

/* A firmware status byte as a net.h result */
static uint8_t from_status(uint8_t err)
{
    switch (err) {
    case 1:   /* success */
    case 136: /* end of file */
        return NET_OK;
    case 212: return NET_BADKEY;
    case 170: return NET_NOTFOUND;
    case 207: return NET_NOREPLY;
    default:  return NET_FAILED;
    }
}

uint8_t net_open(uint8_t method, const char *url, uint16_t body_len)
{
    (void) body_len;
    if (strlen(url) + 3 > DEVSPEC_MAX)
        return NET_FAILED;
    strcpy(spec, "N:");
    strcat(spec, url);
    parsed = 0;
    /* fujinet-lib's open fails only when the FujiNet does not answer; an HTTP error is in the status */
    if (network_open(spec, method == NET_PUT ? OPEN_MODE_HTTP_PUT : OPEN_MODE_HTTP_GET, OPEN_TRANS_NONE) != FN_ERR_OK)
        return NET_NOFUJINET;
    return NET_OK;
}

uint8_t net_write(const uint8_t *data, uint16_t len)
{
    return network_write(spec, data, len) == FN_ERR_OK ? NET_OK : NET_FAILED;
}

uint8_t net_result(void)
{
    uint16_t bw;
    uint8_t conn, err;
    if (network_status(spec, &bw, &conn, &err) != FN_ERR_OK)
        return NET_NOFUJINET;
    return from_status(err);
}

int16_t net_json(const char *pointer, char *buf, uint16_t cap)
{
    int16_t n;
    buf[0] = 0;
    if (!parsed) {
        if (network_json_parse(spec) != FN_ERR_OK)
            return -1;
        parsed = 1;
    }
    n = network_json_query(spec, pointer, buf);
    if (n < 0)
        return -1;
    if ((uint16_t) n >= cap)
        n = cap - 1;
    buf[n] = 0;
    return n;
}

int16_t net_read(uint8_t *buf, uint16_t cap)
{
    uint16_t total = 0, want;
    int16_t n;
    while (total < cap) {
        want = cap - total;
        if (want > 256) want = 256;
        /* network_read returns fewer than asked only at the end of the response */
        n = network_read(spec, buf + total, want);
        if (n < 0)
            return total ? (int16_t) total : -1;
        total += n;
        if ((uint16_t) n < want)
            break;
    }
    return total;
}

void net_close(void)
{
    network_close(spec);
}

uint16_t net_appkey_read(uint16_t creator, uint8_t app, uint8_t key, char *dst, uint16_t max)
{
    static uint8_t tmp[66];
    uint16_t n = 0;
    fuji_set_appkey_details(creator, app, DEFAULT);
    if (!fuji_read_appkey(key, &n, tmp) || n > sizeof(tmp))
        n = 0;
    if (n > max) n = max;
    memcpy(dst, tmp, n);
    dst[n] = 0;
    /* A missing key can read as success with a length and no text (fujinet-lib over the RS-232
       firmware); the Apple II client checks for that the same way. */
    return strlen(dst);
}

uint8_t net_appkey_write(uint16_t creator, uint8_t app, uint8_t key, const char *src)
{
    fuji_set_appkey_details(creator, app, DEFAULT);
    return fuji_write_appkey(key, strlen(src), (uint8_t *) src);
}

#endif /* __TRS80M4__ */
