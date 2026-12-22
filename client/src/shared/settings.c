/* settings.c -- see settings.h. */
#include <string.h>
#include "net.h"
#include "settings.h"

#define AK_CREATOR 0xBEE5
#define AK_APP     0x01
#define AK_URL     0x00
#define AK_APIKEY  0x01

char server_url[URL_MAX + 1] = "http://fujiblogger.example.com";
char api_key[KEYLEN_MAX + 1];

static char tmp[URL_MAX + 1];

void settings_load(void)
{
    uint16_t n = net_appkey_read(AK_CREATOR, AK_APP, AK_URL, tmp, URL_MAX);
    if (n == NET_APPKEY_NOFUJINET)
        return;                 /* the key would wait as long again */
    if (n)
        strcpy(server_url, tmp);
    if (net_appkey_read(AK_CREATOR, AK_APP, AK_APIKEY, tmp, KEYLEN_MAX))
        strcpy(api_key, tmp);
}

uint8_t settings_save(void)
{
    return net_appkey_write(AK_CREATOR, AK_APP, AK_URL, server_url) &&
           net_appkey_write(AK_CREATOR, AK_APP, AK_APIKEY, api_key);
}
