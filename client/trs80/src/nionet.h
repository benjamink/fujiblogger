/* nionet.h -- minimal fujinet-nio NetworkDevice (0xFD) HTTP client for the TRS-80 Model 4/4P, over fn_raw_call.
 * One handle at a time. All calls return 1 on success, 0 on failure (see net_err / net_status). */
#ifndef NIONET_H
#define NIONET_H
#include <stdint.h>

#define NET_GET    1
#define NET_POST   2
#define NET_PUT    3
#define NET_DELETE 4

extern uint8_t  net_err;      /* fn_raw_call transport error, 0 if none */
extern uint8_t  net_status;   /* NIO StatusCode of the last request */
extern uint16_t net_handle;

/* Open <url>. auth may be 0 (no Authorization header). body_len > 0 for POST/PUT with a body. */
uint8_t net_open(uint8_t method, const char *url, const char *auth, uint16_t body_len);
/* Send the whole body (body_len bytes) in packet-sized Writes. */
uint8_t net_write(const uint8_t *data, uint16_t len);
/* Read the (translated) response from offset 0 into buf, up to cap-1 bytes; NUL-terminates. Returns length or 0xFFFF. */
uint16_t net_read(char *buf, uint16_t cap);
/* Run a JSON Pointer query on the cached response body; then net_read returns the value. */
uint8_t net_query(const char *selector);
/* HTTP status of the open handle's response (waits for it); 0 if unknown or on error. */
uint16_t net_http_status(void);
void net_close(void);

#endif
