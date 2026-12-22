/* test_glyph.c -- plat_glyph: UTF-8 to CP437 for the DOS client (msdos/glyph.c). */
#include "platform.h"
#include "tap.h"

/* plat_glyph over the whole of s */
static char g(const char *s)
{
    return plat_glyph((const uint8_t *)s, (const uint8_t *)s + strlen(s));
}

int main(void)
{
    static const char lone[] = "\xC3";

    CHECK_INT(g("\xC3\xA9"), '\x82');   /* e acute */
    CHECK_INT(g("\xC3\xBC"), '\x81');   /* u umlaut */
    CHECK_INT(g("\xC3\xB1"), '\xA4');   /* n tilde */
    CHECK_INT(g("\xC3\x91"), '\xA5');   /* N tilde */
    CHECK_INT(g("\xC2\xA3"), '\x9C');   /* pound */
    CHECK_INT(g("\xC2\xB0"), '\xF8');   /* degree */
    CHECK_INT(g("\xC2\xBD"), '\xAB');   /* one half */
    CHECK_INT(g("\xC2\xAB"), '\xAE');   /* left guillemet */
    CHECK_INT(g("\xC2\xBB"), '\xAF');   /* right guillemet */
    CHECK_INT(g("\xC2\xBF"), '\xA8');   /* inverted question mark */
    CHECK_INT(g("\xC2\xA1"), '\xAD');   /* inverted exclamation mark */
    CHECK_INT(g("\xC3\x9F"), '\xE1');   /* sharp s */
    CHECK_INT(g("\xC3\xA0"), '\x85');   /* a grave */
    CHECK_INT(g("\xC3\xA1"), '\xA0');   /* a acute */
    CHECK_INT(g("\xC3\xA2"), '\x83');   /* a circumflex */
    CHECK_INT(g("\xC3\xA4"), '\x84');   /* a umlaut */
    CHECK_INT(g("\xC3\xA8"), '\x8A');   /* e grave */
    CHECK_INT(g("\xC3\xAA"), '\x88');   /* e circumflex */
    CHECK_INT(g("\xC3\xAB"), '\x89');   /* e umlaut */
    CHECK_INT(g("\xC3\xAD"), '\xA1');   /* i acute */
    CHECK_INT(g("\xC3\xB3"), '\xA2');   /* o acute */
    CHECK_INT(g("\xC3\xB6"), '\x94');   /* o umlaut */
    CHECK_INT(g("\xC3\xBA"), '\xA3');   /* u acute */
    CHECK_INT(g("\xC3\xBF"), '\x98');   /* y umlaut */
    CHECK_INT(g("\xC3\x89"), '\x90');   /* E acute */
    CHECK_INT(g("\xC3\x87"), '\x80');   /* C cedilla */
    CHECK_INT(g("\xC3\x96"), '\x99');   /* O umlaut */
    CHECK_INT(g("\xC3\x9C"), '\x9A');   /* U umlaut */
    CHECK_INT(g("\xC3\x80"), '?');      /* A grave: not in CP437 */
    CHECK_INT(g("\xC2\xA9"), '?');      /* copyright: not in CP437 */
    CHECK_INT(g("\xC2\x80"), '?');      /* U+0080: a control */
    CHECK_INT(g("\xC4\x81"), '?');      /* U+0101 */

    /* punctuation from U+2000 */
    CHECK_INT(g("\xE2\x80\x94"), '-');  /* em dash */
    CHECK_INT(g("\xE2\x80\x93"), '-');  /* en dash */
    CHECK_INT(g("\xE2\x80\x9C"), '"');
    CHECK_INT(g("\xE2\x80\x9D"), '"');
    CHECK_INT(g("\xE2\x80\x98"), '\'');
    CHECK_INT(g("\xE2\x80\x99"), '\'');
    CHECK_INT(g("\xE2\x80\xA6"), '.');  /* ellipsis */
    CHECK_INT(g("\xE2\x82\xAC"), '?');  /* euro */

    /* truncated or malformed */
    CHECK_INT(plat_glyph((const uint8_t *)lone, (const uint8_t *)lone + 1), '?');
    CHECK_INT(g("\xC3" "A"), '?');      /* not a continuation byte */
    CHECK_INT(g("\xE2\x80"), '?');
    CHECK_INT(g("\xE2\x80" "A"), '?');
    CHECK_INT(g("\xF0\x9F\x98\x80"), '?');
    CHECK_INT(g("\xA9"), '?');          /* stray continuation byte */
    CHECK_INT(g("\xC1\xA9"), '?');      /* overlong lead */

    TAP_SUMMARY();
}
