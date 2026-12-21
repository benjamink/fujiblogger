#ifdef __TRS80M4__

/*
  net_init and fn_raw_call for a fujinet-nio on the 4's RS-232 port (19200 baud, 8O1):
  shared/nio_net.c builds net.h's HTTP and appkeys on them.

  Packets go through nioclient, the Z80 client from boot-trs80-4p that FMOUNT,
  FUJIDRV and CONFIG use: the build puts it at D000h in FUJIBLOG/CMD, and it
  does the SLIP framing, FujiBus header and checksum, retries and timeouts.

  Interrupts are off during an exchange: the UART has no FIFO.
*/

#include <stdint.h>
#include <string.h>
#include "fujinet-nio.h"
#include "fn_raw.h"
#include "net.h"

#define NIO_PAYLOAD_MAX 0x2FA   /* the client's request buffer: 0x300 less its 6-byte header */

/* Arguments and results of nio_request(), read by name in the asm */
uint8_t nio_dev, nio_cmd, nio_err, nio_stat;
const void *nio_ptr;
const uint8_t *nio_rptr;
uint16_t nio_len, nio_rlen;

/*
 * The client: nio_request at D003h. A = device, B = command, HL = payload,
 * DE = its length. CF=0: A = NIO status, HL/DE = reply payload in the
 * client's buffer. CF=1: A = 1 timeout, 2-5 a bad reply.
 */
static void nioRequestRaw(void) __naked
{
#asm
    push    ix
    push    iy
    ld      hl,(_nio_len)
    ex      de,hl
    ld      hl,(_nio_ptr)
    ld      a,(_nio_cmd)
    ld      b,a
    ld      a,(_nio_dev)
    di
    call    0xD003
    ei
    jr      c,nioFailed
    ld      (_nio_stat),a
    ld      (_nio_rptr),hl
    ld      (_nio_rlen),de
    xor     a
nioFailed:
    ld      (_nio_err),a
    pop     iy
    pop     ix
    ret
#endasm
}

/* 19200 baud, 8 data bits, odd parity, 1 stop: as FMOUNT and CONFIG set it.
   The value written to E8h matters in MAME (0 breaks it). */
static void uartInit(void) __naked
{
#asm
    ld      a,0x64
    out     (0xEA),a
    ld      a,0xFF
    out     (0xE9),a
    out     (0xE8),a
    ret
#endasm
}

void net_init(void)
{
    uartInit();
}

/* fujinet-nio-lib's request primitive: one request, the reply copied to reply */
uint8_t fn_raw_call(uint8_t device, uint8_t command,
                    const void *request, uint16_t request_length,
                    void *reply, uint16_t reply_capacity,
                    fn_raw_response_t *response)
{
    if (response) {
        response->status = FN_ERR_INTERNAL;
        response->payload_length = 0;
    }
    if (request_length > NIO_PAYLOAD_MAX || (request_length && !request))
        return FN_ERR_INVALID;
    nio_dev = device;
    nio_cmd = command;
    nio_ptr = request;
    nio_len = request_length;
    nioRequestRaw();
    if (nio_err)
        return nio_err == 1 ? FN_ERR_TIMEOUT : FN_ERR_TRANSPORT;
    if (nio_rlen > reply_capacity)
        return FN_ERR_INVALID;
    if (nio_rlen && reply)
        memcpy(reply, nio_rptr, nio_rlen);
    if (response) {
        response->status = nio_stat;
        response->payload_length = nio_rlen;
    }
    return FN_OK;
}

#endif /* __TRS80M4__ */
