/* fn_lib_fake.h -- a scripted fujinet-lib for the host tests: each call takes the next queued answer
 * and adds a letter to fake_log. With the queue empty a call fails at once. */
#ifndef FN_LIB_FAKE_H
#define FN_LIB_FAKE_H
#include <stdint.h>

/* O open, C close, W write, S status, P parse, 4 "set data" mode, 0 "body" mode, Q query, R read, a appkey read, w appkey write */
extern char fake_log[64];
extern char fake_spec[256];      /* the last network_open's */
extern uint8_t fake_mode;
extern uint32_t fake_ticks;      /* bios_ticks() */

void fake_reset(void);
/* Queue an answer: ok, the status byte (S) or the count (Q, R, a), its text, and the seconds it takes */
void fake_answer(uint8_t ok, int value, const char *text, uint16_t seconds);

#endif
