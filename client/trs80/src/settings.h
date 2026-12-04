/* settings.h -- server URL and API key, kept in the fujinet-nio app store (namespace "fujiblogger"). */
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdint.h>

#define URL_MAX 95
#define KEY_MAX 40

extern char server_url[URL_MAX + 1];
extern char api_key[KEY_MAX + 1];

/* Read both values; a missing one keeps its default. Returns 0 if the FujiNet did not answer. */
uint8_t settings_load(void);
/* Write both values. Returns 0 on failure. */
uint8_t settings_save(void);

#endif
