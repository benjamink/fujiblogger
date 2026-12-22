/* fn_raw_fake.h -- a scripted fn_raw_call for the host tests: records each request and replays
 * queued replies in order. With the queue empty it answers FN_ERR_IO. */
#ifndef FN_RAW_FAKE_H
#define FN_RAW_FAKE_H
#include <stdint.h>

#define FAKE_MAX  16      /* requests recorded / replies queued */
#define FAKE_DATA 640     /* bytes kept of each */

struct fake_req {
    uint8_t device, command;
    uint16_t len;
    uint8_t data[FAKE_DATA];
};

extern struct fake_req fake_reqs[FAKE_MAX];
extern int fake_calls;
extern int fake_link_lost;    /* NIO_LINK_LOST() in test_nio_net_f5 (fake/platform.h) */

void fake_reset(void);
/* Queue a reply: fn_raw_call returns rc; when rc is FN_OK, NIO status and the payload */
void fake_reply(uint8_t rc, uint8_t status, const uint8_t *data, uint16_t len);

#endif
