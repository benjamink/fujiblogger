/*
  nio_net.c -- net.h for a fujinet-nio, over fujinet-nio-lib's fn_raw_call(): the machine
  supplies fn_raw_call and net_init (the Model 4's in model4/nio/net.c).

  HTTP is the NetworkDevice (0xFD; fujinet-nio docs/network_device_protocol.md)
  written out here, as in fujinet-battleship and fujinet-fujitzee. JSON fields
  are picked out by the FujiNet: TranslateConfigure on the open handle, then
  Read. The FujiNet keeps the body for repeated queries, but only if nothing
  read the raw body first.

  Appkeys are fujinet-nio-lib's legacy appkey files (persist:///FujiNet/<creator><app><key>.key
  on the FileDevice): written with its fuji_write_appkey, read here with the same request as its
  fuji_read_appkey, so that a FujiNet that does not answer can be told from a missing key.
*/

#include <stdint.h>
#include <string.h>
#include "fujinet-nio.h"
#include "fn_raw.h"
#include "fn_legacy_appkey.h"
#include "net.h"
#include "platform.h"

/* 1 when the NIO's last non-Ok status means the link to the FujiNet failed, not the FujiNet: DOS
   FUJINET.SYS answers a timed-out exchange itself with IOError (its platform.h says so). */
#ifndef NIO_LINK_LOST
#define NIO_LINK_LOST() 0
#endif

/* Body bytes per Write / Read: inside the Model 4 client's 0x300-byte buffers. A build may lower it
   (DOS FUJINET.SYS carries at most 512 bytes of payload, headers included). */
#ifndef NIO_CHUNK
#define NIO_CHUNK 512
#endif
#define CHUNK NIO_CHUNK

#define DEV_NET   0xFD
#define DEV_FILE  0xFE
#define CMD_FILE_READ 0x03
#define CMD_OPEN  0x01
#define CMD_READ  0x02
#define CMD_WRITE 0x03
#define CMD_CLOSE 0x04
#define CMD_INFO  0x05
#define CMD_XLATE 0x07
#define ST_BUSY     3
#define ST_NOTREADY 4
#define PATIENCE  5000          /* NotReady/Busy answers before giving up (a few seconds at 19200 baud) */

static uint8_t req[CHUNK + 16];
static uint8_t rep[CHUNK + 16]; /* the reply of the last call */
static uint16_t rlen;           /* its length */
static uint16_t handle;
static uint16_t wr_off;         /* where the next net_write goes in the request body */
static uint8_t transport_failed;

static uint8_t *put16(uint8_t *p, uint16_t v) { *p++ = v & 255; *p++ = v >> 8; return p; }
static uint8_t *putstr(uint8_t *p, const char *s) { uint16_t n = strlen(s); p = put16(p, n); memcpy(p, s, n); return p + n; }
static uint8_t *puthdr(uint8_t *p) { *p++ = 1; return put16(p, handle); }
static uint16_t le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

/* One request, the reply left in rep/rlen; retries NotReady and DeviceBusy.
   1 when the NIO answered Ok. Once the FujiNet did not answer, sends nothing until net_open: each
   call would wait the whole timeout again. */
static uint8_t call_dev(uint8_t dev, uint8_t cmd, uint16_t len)
{
    static fn_raw_response_t resp;
    uint16_t tries = 0;
    rlen = 0;
    if (transport_failed)
        return 0;
    for (;;) {
        if (fn_raw_call(dev, cmd, req, len, rep, sizeof(rep), &resp) != FN_OK) {
            transport_failed = 1;
            rlen = 0;
            return 0;
        }
        rlen = resp.payload_length;
        if (resp.status != ST_NOTREADY && resp.status != ST_BUSY)
            break;
        if (++tries > PATIENCE)
            return 0;
    }
    if (resp.status != 0 && NIO_LINK_LOST()) {
        transport_failed = 1;
        rlen = 0;
        return 0;
    }
    return resp.status == 0;
}

static uint8_t call(uint8_t cmd, uint16_t len)
{
    return call_dev(DEV_NET, cmd, len);
}

uint8_t net_open(uint8_t method, const char *url, uint16_t body_len)
{
    uint8_t *q = req;
    transport_failed = 0;
    wr_off = 0;
    *q++ = 1; *q++ = method; *q++ = 0x02 | 0x08;   /* version, method, follow_redirects | allow_evict */
    q = putstr(q, url);
    q = put16(q, 0);                               /* no request headers */
    q = put16(q, body_len); q = put16(q, 0);       /* bodyLenHint (u32) */
    q = put16(q, 0);                               /* no response headers */
    if (!call(CMD_OPEN, q - req) || rlen < 6)
        return transport_failed ? NET_NOFUJINET : NET_FAILED;
    handle = le16(rep + 4);
    return NET_OK;
}

uint8_t net_write(const uint8_t *data, uint16_t len)
{
    uint16_t off = 0, n;
    uint8_t *q;
    while (off < len) {
        n = len - off;
        if (n > CHUNK) n = CHUNK;
        q = puthdr(req);
        q = put16(q, wr_off + off); q = put16(q, 0);
        q = put16(q, n);
        memcpy(q, data + off, n);
        if (!call(CMD_WRITE, (q - req) + n) || rlen < 12)
            return transport_failed ? NET_NOFUJINET : NET_FAILED;
        off += le16(rep + 10);                     /* writtenLen */
    }
    wr_off += len;
    return NET_OK;
}

uint8_t net_result(void)
{
    uint16_t http;
    uint8_t *q = puthdr(req);
    if (!call(CMD_INFO, q - req) || rlen < 8)
        return transport_failed ? NET_NOFUJINET : NET_NOREPLY;
    if (!(rep[1] & 0x04))                          /* no HTTP status: the server never answered */
        return NET_NOREPLY;
    http = le16(rep + 6);
    if (http >= 200 && http < 300) return NET_OK;
    if (http == 401 || http == 403) return NET_BADKEY;
    if (http == 404) return NET_NOTFOUND;
    return NET_FAILED;
}

/* Read the response (translated, once a query was made) from offset 0: up to cap bytes. */
static int16_t read_body(uint8_t *buf, uint16_t cap)
{
    uint16_t off = 0, n, want;
    uint8_t *q;
    for (;;) {
        want = cap - off;
        if (want > CHUNK) want = CHUNK;
        if (want == 0) break;
        q = puthdr(req);
        q = put16(q, off); q = put16(q, 0);
        q = put16(q, want);
        if (!call(CMD_READ, q - req) || rlen < 12)
            return -1;
        n = le16(rep + 10);
        if (n > want || n > rlen - 12)
            return -1;
        memcpy(buf + off, rep + 12, n);
        off += n;
        if ((rep[1] & 1) || n == 0)                /* eof */
            break;
    }
    return off;
}

int16_t net_json(const char *pointer, char *buf, uint16_t cap)
{
    int16_t n;
    uint8_t *q = puthdr(req);
    buf[0] = 0;
    *q++ = 1; *q++ = 0;                            /* Json, no flags */
    q = putstr(q, pointer);
    if (!call(CMD_XLATE, q - req))
        return -1;
    n = read_body((uint8_t *) buf, cap - 1);
    if (n < 0)
        return -1;
    buf[n] = 0;
    return n;
}

int16_t net_read(uint8_t *buf, uint16_t cap)
{
    return read_body(buf, cap);
}

void net_close(void)
{
    uint8_t *q = puthdr(req);
    call(CMD_CLOSE, q - req);
}

/*
 * Appkeys
 */

#define AK_SIZE 64                                 /* an appkey's bytes (DEFAULT size) */

static uint8_t *puthex(uint8_t *p, uint8_t v)
{
    static const char hex[] = "0123456789abcdef";
    *p++ = hex[v >> 4];
    *p++ = hex[v & 15];
    return p;
}

uint16_t net_appkey_read(uint16_t creator, uint8_t app, uint8_t key, char *dst, uint16_t max)
{
    uint16_t n = 0;
    uint8_t *q = req;
    *q++ = 1;                                      /* version */
    q = put16(q, 31);
    memcpy(q, "persist:///FujiNet/", 19);
    q = puthex(q + 19, creator >> 8);
    q = puthex(q, creator & 255);
    q = puthex(q, app);
    q = puthex(q, key);
    memcpy(q, ".key", 4);
    q = put16(q + 4, 0); q = put16(q, 0);          /* offset (u32) */
    q = put16(q, AK_SIZE);
    transport_failed = 0;
    dst[0] = 0;
    if (!call_dev(DEV_FILE, CMD_FILE_READ, q - req))
        return transport_failed ? NET_APPKEY_NOFUJINET : 0;
    if (rlen < 10 || rep[0] != 1 || le16(rep + 4) || le16(rep + 6))
        return 0;
    n = le16(rep + 8);
    if (n > AK_SIZE || 10 + n > rlen)
        return 0;
    if (n > max) n = max;
    memcpy(dst, rep + 10, n);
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
