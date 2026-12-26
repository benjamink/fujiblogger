/* fn_lib_fake.c -- see fn_lib_fake.h. */
#include <string.h>
#include "fujinet-fuji.h"
#include "fujinet-network.h"
#include "fn_lib_fake.h"
#include "driver.h"

char fake_log[64];
char fake_spec[256];
uint8_t fake_mode;
uint32_t fake_ticks;
uint8_t driver_state;

static struct { uint8_t ok; int value; const char *text; uint16_t seconds; } queue[16];
static int queued, taken;

void fake_reset(void)
{
    memset(fake_log, 0, sizeof(fake_log));
    queued = taken = 0;
    fake_ticks = 1000;
    driver_state = DRIVER_READY;
    fake_spec[0] = 0;
}

void fake_answer(uint8_t ok, int value, const char *text, uint16_t seconds)
{
    queue[queued].ok = ok;
    queue[queued].value = value;
    queue[queued].text = text;
    queue[queued++].seconds = seconds;
}

static uint8_t next(char call, int *value, const char **text)
{
    fake_log[strlen(fake_log)] = call;
    *value = 0;
    *text = "";
    if (taken == queued)
        return 0;
    *value = queue[taken].value;
    *text = queue[taken].text;
    fake_ticks += queue[taken].seconds * 182UL / 10;
    return queue[taken++].ok;
}

static FN_ERR simple(char call)
{
    int v;
    const char *t;
    return next(call, &v, &t) ? FN_ERR_OK : FN_ERR_IO_ERROR;
}

uint32_t bios_ticks(void) { return fake_ticks; }

FN_ERR network_open(const char *spec, uint8_t mode, uint8_t trans)
{
    (void) trans;
    strcpy(fake_spec, spec);
    fake_mode = mode;
    return simple('O');
}
FN_ERR network_close(const char *spec) { (void) spec; return simple('C'); }
FN_ERR network_write(const char *spec, const void *buf, uint16_t len) { (void) spec; (void) buf; (void) len; return simple('W'); }
FN_ERR network_json_parse(const char *spec) { (void) spec; return simple('P'); }
FN_ERR network_http_set_mode(const char *spec, uint8_t mode) { (void) spec; return simple('0' + mode); }

FN_ERR network_status(const char *spec, uint16_t *avail, uint8_t *conn, uint8_t *err)
{
    int v;
    const char *t;
    uint8_t ok = next('S', &v, &t);
    (void) spec;
    if (!ok)
        return FN_ERR_IO_ERROR;
    *avail = 0;
    *conn = 0;
    *err = (uint8_t) v;
    return FN_ERR_OK;
}

static int16_t counted(char call, char *buf)
{
    int v;
    const char *t;
    uint8_t ok = next(call, &v, &t);
    if (!ok)
        return -1;
    memcpy(buf, t, strlen(t));
    return (int16_t) v;
}
int16_t network_json_query(const char *spec, const char *query, char *buf) { (void) spec; (void) query; return counted('Q', buf); }
int16_t network_read(const char *spec, void *buf, uint16_t len) { (void) spec; (void) len; return counted('R', (char *) buf); }

void fuji_set_appkey_details(uint16_t creator, uint8_t app, uint8_t size) { (void) creator; (void) app; (void) size; }

uint8_t fuji_read_appkey(uint8_t key, uint16_t *len, uint8_t *data)
{
    int16_t n = counted('a', (char *) data);
    (void) key;
    if (n < 0)
        return 0;
    *len = (uint16_t) n;
    return 1;
}

uint8_t fuji_write_appkey(uint8_t key, uint16_t len, uint8_t *data)
{
    (void) key; (void) len; (void) data;
    return simple('w') == FN_ERR_OK;
}
