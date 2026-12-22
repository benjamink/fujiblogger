/* tap.h -- minimal check macros for the host tests. Include once per test program, call
 * TAP_SUMMARY() at the end of main. */
#ifndef TAP_H
#define TAP_H
#include <stdio.h>
#include <string.h>

static int tap_run, tap_failed;

#define CHECK(cond) do { \
    tap_run++; \
    if (!(cond)) { tap_failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define CHECK_STR(a, b) do { \
    const char *tap_a = (a), *tap_b = (b); \
    tap_run++; \
    if (strcmp(tap_a, tap_b) != 0) { tap_failed++; \
        printf("FAIL %s:%d: %s == %s\n  got \"%s\"\n  want \"%s\"\n", __FILE__, __LINE__, #a, #b, tap_a, tap_b); } \
} while (0)

#define CHECK_INT(a, b) do { \
    long tap_a = (long)(a), tap_b = (long)(b); \
    tap_run++; \
    if (tap_a != tap_b) { tap_failed++; \
        printf("FAIL %s:%d: %s == %s (got %ld, want %ld)\n", __FILE__, __LINE__, #a, #b, tap_a, tap_b); } \
} while (0)

#define TAP_SUMMARY() do { \
    printf("%s: %d checks, %d failed\n", __FILE__, tap_run, tap_failed); \
    return tap_failed ? 1 : 0; \
} while (0)

#endif
