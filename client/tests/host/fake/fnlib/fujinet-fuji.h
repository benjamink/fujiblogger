/* fujinet-fuji.h -- see fujinet-network.h beside it. */
#ifndef FAKE_FUJINET_FUJI_H
#define FAKE_FUJINET_FUJI_H
#include <stdint.h>

#define MAX_APPKEY_LEN 64
#define DEFAULT 0
void fuji_set_appkey_details(uint16_t creator, uint8_t app, uint8_t size);
uint8_t fuji_read_appkey(uint8_t key, uint16_t *len, uint8_t *data);
uint8_t fuji_write_appkey(uint8_t key, uint16_t len, uint8_t *data);

#endif
