/* fujinet-network.h -- the part of fujinet-lib that msdos/fujinet/net.c uses, for test_fujinet_net:
 * fake/fn_lib_fake.c implements it. */
#ifndef FAKE_FUJINET_NETWORK_H
#define FAKE_FUJINET_NETWORK_H
#include <stdint.h>

#define FN_ERR_OK 0
#define FN_ERR_IO_ERROR 1
typedef uint8_t FN_ERR;

#define NETWORK_SUCCESS           1
#define NETWORK_ERROR_END_OF_FILE 136
#define OPEN_MODE_HTTP_GET 0x04
#define OPEN_MODE_HTTP_PUT 0x08
#define OPEN_TRANS_NONE    0
#define HTTP_CHAN_MODE_BODY          0
#define HTTP_CHAN_MODE_POST_SET_DATA 4

FN_ERR network_open(const char *spec, uint8_t mode, uint8_t trans);
FN_ERR network_close(const char *spec);
FN_ERR network_write(const char *spec, const void *buf, uint16_t len);
FN_ERR network_status(const char *spec, uint16_t *avail, uint8_t *conn, uint8_t *err);
FN_ERR network_json_parse(const char *spec);
FN_ERR network_http_set_mode(const char *spec, uint8_t mode);
int16_t network_json_query(const char *spec, const char *query, char *buf);
int16_t network_read(const char *spec, void *buf, uint16_t len);

#endif
