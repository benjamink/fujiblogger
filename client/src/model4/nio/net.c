#ifdef __TRS80M4__

/*
  net.h for a fujinet-nio on the 4's RS-232 port (19200 baud, 8O1).

  Packets go through nioclient, the Z80 client from boot-trs80-4p that FMOUNT,
  FUJIDRV and CONFIG use: the build puts it at D000h in FUJIBLOG/CMD, and it
  does the SLIP framing, FujiBus header and checksum, retries and timeouts.
  HTTP is the NetworkDevice (0xFD; fujinet-nio docs/network_device_protocol.md)
  written out here, as in fujinet-battleship and fujinet-fujitzee. JSON fields
  are picked out by the FujiNet: TranslateConfigure on the open handle, then
  Read. The FujiNet keeps the body for repeated queries, but only if nothing
  read the raw body first.

  Appkeys are fujinet-nio-lib's legacy appkey calls
  (persist:///FujiNet/<creator><app><key>.key on the FileDevice), over
  fn_raw_call() below.

  Interrupts are off during an exchange: the UART has no FIFO.
*/

#include <stdint.h>
#include <string.h>
#include "fujinet-nio.h"
#include "fn_raw.h"
#include "fn_legacy_appkey.h"
#include "../net.h"

#define NIO_PAYLOAD_MAX 0x2FA   /* the client's request buffer: 0x300 less its 6-byte header */
#define CHUNK 512               /* body bytes per Write / Read: inside the client's 0x300-byte buffers */

#define DEV_NET   0xFD
#define CMD_OPEN  0x01
#define CMD_READ  0x02
#define CMD_WRITE 0x03
#define CMD_CLOSE 0x04
#define CMD_INFO  0x05
#define CMD_XLATE 0x07
#define ST_BUSY     3
#define ST_NOTREADY 4
#define PATIENCE  5000          /* NotReady/Busy answers before giving up (a few seconds at 19200 baud) */

/* Arguments and results of nio_request(), read by name in the asm */
uint8_t nio_dev, nio_cmd, nio_err, nio_stat;
const void *nio_ptr;
const uint8_t *nio_rptr;
uint16_t nio_len, nio_rlen;

static uint8_t req[CHUNK + 16];
static uint16_t handle;
static uint16_t wr_off;         /* where the next net_write goes in the request body */
static uint8_t transport_failed;

/*
 * The client: nio_request at D003h. A = device, B = command, HL = payload,
 * DE = its length. CF=0: A = NIO status, HL/DE = reply payload in the
 * client's buffer. CF=1: A = 1 timeout, 2-5 a bad reply.
 */
static void nioRequestRaw(void) __naked
{
#asm
    push    ix
    push    iy
    ld      hl,(_nio_len)
    ex      de,hl
    ld      hl,(_nio_ptr)
    ld      a,(_nio_cmd)
    ld      b,a
    ld      a,(_nio_dev)
    di
    call    0xD003
    ei
    jr      c,nioFailed
    ld      (_nio_stat),a
    ld      (_nio_rptr),hl
    ld      (_nio_rlen),de
    xor     a
nioFailed:
    ld      (_nio_err),a
    pop     iy
    pop     ix
    ret
#endasm
}

/* 19200 baud, 8 data bits, odd parity, 1 stop: as FMOUNT and CONFIG set it.
   The value written to E8h matters in MAME (0 breaks it). */
static void uartInit(void) __naked
{
#asm
    ld      a,0x64
    out     (0xEA),a
    ld      a,0xFF
    out     (0xE9),a
    out     (0xE8),a
    ret
#endasm
}

void net_init(void)
{
    uartInit();
}

/* fujinet-nio-lib's request primitive, for the legacy appkey calls */
uint8_t fn_raw_call(uint8_t device, uint8_t command,
                    const void *request, uint16_t request_length,
                    void *reply, uint16_t reply_capacity,
                    fn_raw_response_t *response)
{
    if (response) {
        response->status = FN_ERR_INTERNAL;
        response->payload_length = 0;
    }
    if (request_length > NIO_PAYLOAD_MAX || (request_length && !request))
        return FN_ERR_INVALID;
    nio_dev = device;
    nio_cmd = command;
    nio_ptr = request;
    nio_len = request_length;
    nioRequestRaw();
    if (nio_err)
        return nio_err == 1 ? FN_ERR_TIMEOUT : FN_ERR_TRANSPORT;
    if (nio_rlen > reply_capacity)
        return FN_ERR_INVALID;
    if (nio_rlen && reply)
        memcpy(reply, nio_rptr, nio_rlen);
    if (response) {
        response->status = nio_stat;
        response->payload_length = nio_rlen;
    }
    return FN_OK;
}

/*
 * NetworkDevice
 */

static uint8_t *put16(uint8_t *p, uint16_t v) { *p++ = v & 255; *p++ = v >> 8; return p; }
static uint8_t *putstr(uint8_t *p, const char *s) { uint16_t n = strlen(s); p = put16(p, n); memcpy(p, s, n); return p + n; }
static uint8_t *puthdr(uint8_t *p) { *p++ = 1; return put16(p, handle); }
static uint16_t le16(const uint8_t *p) { return p[0] | (p[1] << 8); }

/* One request, the reply left in nio_rptr/nio_rlen; retries NotReady and DeviceBusy.
   1 when the NIO answered Ok. */
static uint8_t call(uint8_t cmd, uint16_t len)
{
    uint16_t tries = 0;
    for (;;) {
        nio_dev = DEV_NET;
        nio_cmd = cmd;
        nio_ptr = req;
        nio_len = len;
        nioRequestRaw();
        if (nio_err) {
            transport_failed = 1;
            return 0;
        }
        if (nio_stat != ST_NOTREADY && nio_stat != ST_BUSY)
            break;
        if (++tries > PATIENCE)
            return 0;
    }
    return nio_stat == 0;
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
    if (!call(CMD_OPEN, q - req) || nio_rlen < 6)
        return transport_failed ? NET_NOFUJINET : NET_FAILED;
    handle = le16(nio_rptr + 4);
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
        if (!call(CMD_WRITE, (q - req) + n) || nio_rlen < 12)
            return transport_failed ? NET_NOFUJINET : NET_FAILED;
        off += le16(nio_rptr + 10);                /* writtenLen */
    }
    wr_off += len;
    return NET_OK;
}

uint8_t net_result(void)
{
    uint16_t http;
    uint8_t *q = puthdr(req);
    if (!call(CMD_INFO, q - req) || nio_rlen < 8)
        return transport_failed ? NET_NOFUJINET : NET_NOREPLY;
    if (!(nio_rptr[1] & 0x04))                     /* no HTTP status: the server never answered */
        return NET_NOREPLY;
    http = le16(nio_rptr + 6);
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
        if (!call(CMD_READ, q - req) || nio_rlen < 12)
            return -1;
        n = le16(nio_rptr + 10);
        if (n > want || n > nio_rlen - 12)
            return -1;
        memcpy(buf + off, nio_rptr + 12, n);
        off += n;
        if ((nio_rptr[1] & 1) || n == 0)           /* eof */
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
