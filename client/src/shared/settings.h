/* settings.h -- server URL and API key, in the FujiNet appkeys the Apple II client uses
 * (creator BEE5h, app 1: key 0 the URL, key 1 the API key). */
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdint.h>

#define URL_MAX 63      /* an appkey holds 64 bytes */
#define KEYLEN_MAX 40   /* the API key */

extern char server_url[URL_MAX + 1];
extern char api_key[KEYLEN_MAX + 1];

/* Read both values; a missing one keeps its default. When the FujiNet does not answer the first,
 * the second is not tried. */
void settings_load(void);
/* Write both values. Returns 0 on failure. */
uint8_t settings_save(void);

#endif
