/* test_doc.c -- characterization tests for doc.c: pin the current wrapping behaviour. */
#include <stdlib.h>
#include "doc.h"
#include "tap.h"

static void set(const char *s)
{
    doc_len = (uint16_t)strlen(s);
    memcpy(doc, s, doc_len);
    doc_wrap_all();
}

static void set_n(const char *s, uint16_t n)
{
    doc_len = n;
    memcpy(doc, s, n);
    doc_wrap_all();
}

/* line i's text, trimmed of padding, returned in a static buffer; *len gets doc_text's return */
static char *text(uint16_t i, uint8_t *len)
{
    static char buf[DOC_WIDTH + 1];
    uint8_t n = doc_text(i, buf);
    buf[n] = 0;
    if (len)
        *len = n;
    return buf;
}

static void test_trailing_newline(void)
{
    uint8_t n;
    set("hello\n");
    CHECK_INT(doc_lines, 2);
    CHECK_INT(doc_line[1], 6);
    CHECK_STR(text(0, &n), "hello");
    CHECK_INT(n, 5);
    CHECK_STR(text(1, &n), "");
    CHECK_INT(n, 0);
}

static void test_long_word_cut(void)
{
    uint8_t n;
    char s[101];
    memset(s, 'a', 100);
    s[100] = 0;
    set(s);
    CHECK_INT(doc_lines, 2);
    text(0, &n);
    CHECK_INT(n, 78);
    text(1, &n);
    CHECK_INT(n, 22);
}

static void test_word_wrap(void)
{
    uint8_t n;
    char s[81];
    int i;
    for (i = 0; i < 40; i++) {
        s[2 * i] = 'x';
        s[2 * i + 1] = ' ';
    }
    s[80] = 0;
    set(s);
    CHECK_INT(doc_lines, 2);
    text(0, &n);
    CHECK(n <= 78);
    CHECK_INT(n, 78);
    /* the break falls right after a space: a word boundary */
    CHECK_INT(doc[doc_line[1] - 1], ' ');
    CHECK_INT(doc_line[1], 78);
    text(1, &n);
    CHECK_INT(n, 2);
}

static void test_wrap_at_last_space(void)
{
    char s[100];
    /* 70 a's, space, 20 b's: the word does not fit, so it moves to line 1 whole */
    memset(s, 'a', 70);
    s[70] = ' ';
    memset(s + 71, 'b', 20);
    s[91] = 0;
    set(s);
    CHECK_INT(doc_lines, 2);
    CHECK_INT(doc_line[1], 71);
}

static void test_text_control_chars(void)
{
    char out[DOC_WIDTH + 1];
    uint8_t n;
    set("a\tb\x01" "c");
    n = doc_text(0, out);
    CHECK_INT(n, 5);
    out[n] = 0;
    CHECK_STR(out, "a b c");
}

static void test_text_utf8(void)
{
    char out[DOC_WIDTH + 1];
    uint8_t n;
    set("caf\xC3\xA9!");
    n = doc_text(0, out);
    out[n] = 0;
    CHECK_STR(out, "caf?!");
    CHECK_INT(n, 5);
}

static void test_text_cr(void)
{
    char out[DOC_WIDTH + 1];
    uint8_t n;
    set("ab\r\n");
    n = doc_text(0, out);
    out[n] = 0;
    CHECK_STR(out, "ab");
    CHECK_INT(doc_lines, 2);
}

static void test_text_padding(void)
{
    char out[DOC_WIDTH + 1];
    set("ab");
    doc_text(0, out);
    CHECK_INT(out[2], ' ');
    CHECK_INT(out[DOC_WIDTH - 1], ' ');
    CHECK_INT(out[DOC_WIDTH], 0);
}

static void test_edit_matches_rewrap(void)
{
    static uint16_t fresh[DOC_LINES];
    static const char *orig = "abc\ndef\nghi";
    uint16_t at = 5, first, i, lines;

    set(orig);
    CHECK_INT(doc_lines, 3);
    /* insert "zz" at 5: shift the tail and splice, as the editor does */
    memmove(doc + at + 2, doc + at, doc_len - at);
    memcpy(doc + at, "zz", 2);
    doc_len += 2;
    first = doc_edit(at, 0, 2);
    CHECK(first <= doc_line_of(at));
    lines = doc_lines;
    memcpy(fresh, doc_line, sizeof(uint16_t) * lines);
    doc_wrap_all();
    CHECK_INT(doc_lines, lines);
    for (i = 0; i < lines; i++)
        CHECK_INT(doc_line[i], fresh[i]);
}

static void test_edit_long_text(void)
{
    /* an edit that rewraps many lines still lands on the same lines as a fresh wrap */
    static uint16_t fresh[DOC_LINES];
    char s[2000];
    uint16_t i, lines;
    for (i = 0; i < 1999; i++)
        s[i] = (i % 7 == 6) ? ' ' : 'w';
    set_n(s, 1999);
    memmove(doc + 10 + 5, doc + 10, doc_len - 10);
    memcpy(doc + 10, "ABCDE", 5);
    doc_len += 5;
    doc_edit(10, 0, 5);
    lines = doc_lines;
    memcpy(fresh, doc_line, sizeof(uint16_t) * lines);
    doc_wrap_all();
    CHECK_INT(doc_lines, lines);
    CHECK(memcmp(fresh, doc_line, sizeof(uint16_t) * lines) == 0);
}

static void test_edit_delete(void)
{
    /* removing bytes (old_n > 0), as the editor's delete keys do, lands on the lines of a fresh wrap */
    static uint16_t fresh[DOC_LINES];
    char s[400];
    uint16_t i, lines, at = 75, first;
    for (i = 0; i < 399; i++)
        s[i] = (i % 9 == 8) ? ' ' : 'd';
    set_n(s, 399);
    CHECK_INT(doc_lines, 6);
    /* delete 12 bytes across the first line break */
    memmove(doc + at, doc + at + 12, doc_len - at - 12);
    doc_len -= 12;
    first = doc_edit(at, 12, 0);
    CHECK(first <= doc_line_of(at));
    lines = doc_lines;
    memcpy(fresh, doc_line, sizeof(uint16_t) * lines);
    doc_wrap_all();
    CHECK_INT(doc_lines, lines);
    CHECK(memcmp(fresh, doc_line, sizeof(uint16_t) * lines) == 0);
    /* deleting the only newline joins two lines */
    set("ab\ncd");
    memmove(doc + 2, doc + 3, 2);
    doc_len = 4;
    doc_edit(2, 1, 0);
    CHECK_INT(doc_lines, 1);
    CHECK_INT(doc_changed_end, DOC_ALL);
    CHECK_STR(text(0, 0), "abcd");
}

static void test_line_of(void)
{
    set("one\ntwo\nthree");
    CHECK_INT(doc_line_of(doc_len), doc_lines - 1);
    CHECK_INT(doc_line_of(0), 0);
    CHECK_INT(doc_line_of(4), 1);
    set("end\n");
    CHECK_INT(doc_line_of(doc_len), doc_lines - 1);
    CHECK_INT(doc_lines, 2);
}

int main(void)
{
    test_trailing_newline();
    test_long_word_cut();
    test_word_wrap();
    test_wrap_at_last_space();
    test_text_control_chars();
    test_text_utf8();
    test_text_cr();
    test_text_padding();
    test_edit_matches_rewrap();
    test_edit_long_text();
    test_edit_delete();
    test_line_of();
    TAP_SUMMARY();
}
