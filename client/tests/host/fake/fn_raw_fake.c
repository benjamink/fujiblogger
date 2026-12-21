/* fn_raw_fake.c -- the scripted fn_raw_call (see fn_raw_fake.h), and the legacy appkey calls
 * nio_net.c links against, stubbed out. */
#include <string.h>
#include "fujinet-nio.h"
#include "fn_raw.h"
#include "fn_legacy_appkey.h"
#include "fn_raw_fake.h"

struct fake_req fake_reqs[FAKE_MAX];
int fake_calls;
int fake_link_lost;

static struct {
    uint8_t rc, status;
    uint16_t len;
    uint8_t data[FAKE_DATA];
} replies[FAKE_MAX];
static int queued, next;

void fake_reset(void)
{
    memset(fake_reqs, 0, sizeof(fake_reqs));
    fake_calls = queued = next = 0;
}

void fake_reply(uint8_t rc, uint8_t status, const uint8_t *data, uint16_t len)
{
    replies[queued].rc = rc;
    replies[queued].status = status;
    replies[queued].len = len;
    if (len)
        memcpy(replies[queued].data, data, len);
    queued++;
}

uint8_t fn_raw_call(uint8_t device, uint8_t command,
                    const void *payload, uint16_t payload_length,
                    void *reply, uint16_t reply_capacity,
                    fn_raw_response_t *response)
{
    if (fake_calls < FAKE_MAX) {
        struct fake_req *r = &fake_reqs[fake_calls];
        r->device = device;
        r->command = command;
        r->len = payload_length;
        memcpy(r->data, payload, payload_length < FAKE_DATA ? payload_length : FAKE_DATA);
    }
    fake_calls++;
    if (next >= queued)
        return FN_ERR_IO;
    if (replies[next].rc != FN_OK)
        return replies[next++].rc;
    if (replies[next].len > reply_capacity)
        return FN_ERR_INVALID;
    memcpy(reply, replies[next].data, replies[next].len);
    response->status = replies[next].status;
    response->payload_length = replies[next].len;
    next++;
    return FN_OK;
}

void fuji_set_appkey_details(uint16_t creator_id, uint8_t app_id, enum AppKeySize keysize)
{
    (void)creator_id; (void)app_id; (void)keysize;
}

bool fuji_read_appkey(uint8_t key_id, uint16_t *count, uint8_t *data)
{
    (void)key_id; (void)data;
    *count = 0;
    return false;
}

bool fuji_write_appkey(uint8_t key_id, uint16_t count, uint8_t *data)
{
    (void)key_id; (void)count; (void)data;
    return false;
}
