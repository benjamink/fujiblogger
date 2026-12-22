/* platform.h (host tests) -- the Model 4's layout and '?' for non-ASCII: what doc.c needs of a platform. */
#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>

#define SCR_COLS  80
#define SCR_ROWS  24
#define UI_TOP    3
#define UI_ROWS   18
#define UI_STATUS 22
#define UI_FOOT   23

/* The display character for a byte >= 0x80 at p */
#define plat_glyph(p, end) '?'

/* test_nio_net_f5: nio_net.c's link-lost hook, as DOS FUJINET.SYS has one; set by the test */
#ifdef FAKE_LINK_LOST
extern int fake_link_lost;
#define NIO_LINK_LOST() fake_link_lost
#endif

#endif
