/* net.h -- what FujiBlogger needs from a FujiNet: HTTP GET/PUT, JSON fields of the reply, and appkeys.
 * Each machine implements it; the Model 4 and MS-DOS have two, chosen by their build.sh (FUJINET=):
 *   shared/nio_net.c      fujinet-nio's NetworkDevice over fujinet-nio-lib's fn_raw_call, which
 *                         model4/nio/net.c sends through nioclient (boot-trs80-4p) at D000h
 *   model4/fujinet/net.c  fujinet-firmware's RS-232 build, through fujinet-lib
 *   msdos/fujinet/net.c   the same, through its FUJINET.SYS
 * One request at a time. */
#ifndef NET_H
#define NET_H
#include <stdint.h>

#define NET_GET 1
#define NET_PUT 3

/* Results */
#define NET_OK        0
#define NET_NOFUJINET 1   /* the FujiNet did not answer */
#define NET_NOREPLY   2   /* the server did not answer */
#define NET_BADKEY    3   /* HTTP 401/403 */
#define NET_NOTFOUND  4   /* HTTP 404 */
#define NET_FAILED    5   /* any other failure */

void net_init(void);
/* Starts a request. A PUT then needs exactly body_len bytes through net_write, in one call or more. */
uint8_t net_open(uint8_t method, const char *url, uint16_t body_len);
uint8_t net_write(const uint8_t *data, uint16_t len);
/* Waits for the response: NET_OK for HTTP 2xx. */
uint8_t net_result(void);
/* The value at JSON Pointer `pointer` (e.g. "/0/title") in the response, NUL-terminated in buf;
 * a missing field is "". Returns the length, or -1. buf must hold at least NET_JSON_MIN bytes:
 * fujinet-lib's query cannot be bounded, so keep to fields shorter than that. */
#define NET_JSON_MIN 256
int16_t net_json(const char *pointer, char *buf, uint16_t cap);
/* The raw response (use instead of net_json, not after it): up to cap bytes into buf, reading until
 * the response ends. Returns the count (cap when there was more), or -1. */
int16_t net_read(uint8_t *buf, uint16_t cap);
void net_close(void);

/* Appkeys, as on the other FujiNet machines (fujinet-nio keeps them in persist:///FujiNet/).
 * Values are at most 64 bytes. read returns the length, 0 if missing or on failure, and
 * NET_APPKEY_NOFUJINET (dst "") when the FujiNet did not answer. */
#define NET_APPKEY_NOFUJINET 0xFFFF
uint16_t net_appkey_read(uint16_t creator, uint8_t app, uint8_t key, char *dst, uint16_t max);
uint8_t net_appkey_write(uint16_t creator, uint8_t app, uint8_t key, const char *src);

#endif
