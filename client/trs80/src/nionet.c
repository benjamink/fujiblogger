/* nionet.c -- see nionet.h. Wire format: fujinet-nio docs/network_device_protocol.md. */
#include <string.h>
#include "fn_raw.h"
#include "nionet.h"

#define DEV_NET   0xFD
#define CMD_OPEN  0x01
#define CMD_READ  0x02
#define CMD_WRITE 0x03
#define CMD_CLOSE 0x04
#define CMD_INFO  0x05
#define CMD_XLATE 0x07
#define ST_BUSY     3
#define ST_NOTREADY 4
#define CHUNK       512           /* body bytes per Write / Read: well inside the client's 0x300-byte buffers */

uint8_t  net_err;
uint8_t  net_status;
uint16_t net_handle;

static uint8_t req[CHUNK + 16];
static uint8_t rsp[CHUNK + 16];
static fn_raw_response_t rr;

static uint8_t *put16(uint8_t *p, uint16_t v) { *p++ = v & 255; *p++ = v >> 8; return p; }
static uint8_t *putstr(uint8_t *p, const char *s) { uint16_t n = strlen(s); p = put16(p, n); memcpy(p, s, n); return p + n; }
static uint8_t *puthdr(uint8_t *p) { *p++ = 1; return put16(p, net_handle); }

/* One request; retries NotReady and DeviceBusy. */
static uint8_t call(uint8_t cmd, uint16_t len)
{
    uint16_t tries = 0;
    for (;;) {
        net_err = fn_raw_call(DEV_NET, cmd, req, len, rsp, sizeof(rsp), &rr);
        net_status = rr.status;
        if (net_err) return 0;
        if (net_status != ST_NOTREADY && net_status != ST_BUSY) break;
        if (++tries > 5000) return 0;
    }
    return net_status == 0;
}

uint8_t net_open(uint8_t method, const char *url, const char *auth, uint16_t body_len)
{
    uint8_t *q = req;
    *q++ = 1; *q++ = method; *q++ = 0x02;      /* version, method, follow_redirects */
    q = putstr(q, url);
    if (auth) {
        q = put16(q, 1);
        q = putstr(q, "Authorization");
        q = putstr(q, auth);
    } else
        q = put16(q, 0);
    q = put16(q, body_len); q = put16(q, 0);   /* bodyLenHint (u32) */
    q = put16(q, 0);                           /* no response headers */
    if (!call(CMD_OPEN, q - req)) return 0;
    net_handle = rsp[4] | (rsp[5] << 8);
    return 1;
}

uint8_t net_write(const uint8_t *data, uint16_t len)
{
    uint16_t off = 0, n;
    uint8_t *q;
    while (off < len) {
        n = len - off;
        if (n > CHUNK) n = CHUNK;
        q = puthdr(req);
        q = put16(q, off); q = put16(q, 0);
        q = put16(q, n);
        memcpy(q, data + off, n);
        if (!call(CMD_WRITE, (q - req) + n)) return 0;
        off += rsp[10] | (rsp[11] << 8);       /* writtenLen */
    }
    return 1;
}

uint16_t net_read(char *buf, uint16_t cap)
{
    uint16_t off = 0, n, want;
    uint8_t *q;
    for (;;) {
        want = cap - 1 - off;
        if (want > CHUNK) want = CHUNK;
        if (want == 0) break;
        q = puthdr(req);
        q = put16(q, off); q = put16(q, 0);
        q = put16(q, want);
        if (!call(CMD_READ, q - req)) return 0xFFFF;
        n = rsp[10] | (rsp[11] << 8);
        memcpy(buf + off, rsp + 12, n);
        off += n;
        if ((rsp[1] & 1) || n == 0) break;
    }
    buf[off] = 0;
    return off;
}

uint8_t net_query(const char *selector)
{
    uint8_t *q = puthdr(req);
    *q++ = 1; *q++ = 0;                        /* Json, flags 0 */
    q = putstr(q, selector);
    return call(CMD_XLATE, q - req);
}

uint16_t net_http_status(void)
{
    uint8_t *q = puthdr(req);
    if (!call(CMD_INFO, q - req) || !(rsp[1] & 0x04)) return 0;
    return rsp[6] | (rsp[7] << 8);
}

void net_close(void)
{
    uint8_t *q = puthdr(req);
    call(CMD_CLOSE, q - req);
}
