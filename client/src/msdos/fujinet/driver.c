/* driver.c -- see driver.h. INT F5h as FujiNetWIFI/fujinet-msdos's sys/intf5.c has it. */
#include <dos.h>
#include <fujinet-fuji.h>
#include "driver.h"

#define F5_INT 0xF5

uint8_t driver_state;

uint32_t bios_ticks(void)
{
    /* From the BIOS's memory: INT 1Ah would clear the midnight flag DOS advances the date by */
    uint32_t volatile far *count = (uint32_t volatile far *) MK_FP(0x40, 0x6C);
    uint32_t t;
    do
        t = *count;
    while (t != *count);        /* a tick between its two words */
    return t;
}

/* 1 when the INT F5h handler's segment starts with a block device header, as both FUJINET.SYS and the
 * ISA card's ROM do. An unused vector can hold leftovers of the BIOS's start-up stack, and calling
 * that would hang the machine. */
static uint8_t has_driver(void)
{
    void far *isr = (void far *) _dos_getvect(F5_INT);
    uint16_t far *hdr;
    uint8_t units;

    if (!isr || !FP_SEG(isr))
        return 0;
    hdr = (uint16_t far *) MK_FP(FP_SEG(isr), 0);
    units = *(uint8_t far *) MK_FP(FP_SEG(isr), 10);
    /* attributes (bit 15: a character device), strategy and interrupt entries, units */
    return !(hdr[2] & 0x8000) && hdr[3] && hdr[4] && units >= 1 && units <= 26;
}

uint8_t driver_find(void)
{
    static AdapterConfig ac;
    uint32_t start;

    if (!has_driver())
        return driver_state = DRIVER_NONE;
    start = bios_ticks();
    if (fuji_get_adapter_config(&ac))
        return driver_state = DRIVER_READY;
    /* fujinet-nio's driver turns down every call but its own, at once */
    return driver_state = driver_gave_up(start, bios_ticks()) ? DRIVER_SILENT : DRIVER_NIO;
}
