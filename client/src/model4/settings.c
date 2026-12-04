/* settings.c -- see settings.h. */
#include <string.h>
#include "net.h"
#include "settings.h"

#define APPKEY_CREATOR    0xBEE5
#define APPKEY_APP        0x01
#define APPKEY_KEY_URL    0x00
#define APPKEY_KEY_APIKEY 0x01

char server_url[URL_MAX + 1] = "http://fujiblogger.example.com";
char api_key[KEY_MAX + 1];

static char tmp[URL_MAX + 1];

void settings_load(void)
{
    if (net_appkey_read(APPKEY_CREATOR, APPKEY_APP, APPKEY_KEY_URL, tmp, URL_MAX))
        strcpy(server_url, tmp);
    if (net_appkey_read(APPKEY_CREATOR, APPKEY_APP, APPKEY_KEY_APIKEY, tmp, KEY_MAX))
        strcpy(api_key, tmp);
}

uint8_t settings_save(void)
{
    return net_appkey_write(APPKEY_CREATOR, APPKEY_APP, APPKEY_KEY_URL, server_url) &&
           net_appkey_write(APPKEY_CREATOR, APPKEY_APP, APPKEY_KEY_APIKEY, api_key);
}
