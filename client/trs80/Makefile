# FujiBlogger for the TRS-80 Model 4/4P (LS-DOS 6.3), talking to a fujinet-nio over RS-232.
# Built with z88dk (sccz80) into a raw binary loaded at 3000h, then into FUJIBLOG/CMD together with
# the fujinet-nio serial client (nioclient_config, at D000h).
#
#   make              build/FUJIBLOG.CMD
#   make mame-smoke   boot it in MAME against the fujinet-nio POSIX build and a local server (see README.md)
#
# It builds on code from three fujinet-nio checkouts (all GPL-3.0); point these at yours:
#   NIO_CONFIG  console, widgets, serial glue, crt0.asm, trimbss.sh
#   NIO_LIB     app-store client
#   BOOT_4P     nioclient_config (the serial client), /CMD builder
NIO_WORKSPACE ?= $(HOME)/dev/fujinet-nio-workspace
NIO_CONFIG    ?= $(NIO_WORKSPACE)/repos/nio-config
NIO_LIB       ?= $(NIO_WORKSPACE)/repos/fujinet-nio-lib
BOOT_4P       ?= $(NIO_WORKSPACE)/external/boot-trs80-4p

ZCCCFG ?= /usr/share/z88dk/lib/config
export ZCCCFG

T80     = $(NIO_CONFIG)/src/platform/trs80
ZCC     = zcc +z80 -clib=classic -compiler=sccz80 -Isrc -I$(T80) -I$(NIO_CONFIG)/include/common -I$(NIO_CONFIG)/include -I$(NIO_LIB)/include
ASM     = z88dk-z80asm -b -mz80 -m -r0x3000 -L$(ZCCCFG)/../clibs/z80 -L$(ZCCCFG)/../clibs -lz80_clib -lndos -lz80_crt0
BUILD   = build
VPATH   = src:$(T80):$(NIO_LIB)/src/common

APP     = fb4p nionet settings ui
GLUE    = trs80_console ui_widgets fnctl_trs80 fn_raw_trs80
LIBSRC  = fn_appstore_common fn_appstore_default fn_appstore_read fn_appstore_write fn_appstore_delete
OBJS    = $(APP:%=$(BUILD)/%.o) $(GLUE:%=$(BUILD)/%.o) $(LIBSRC:%=$(BUILD)/%.o)
ASMSRC  = $(T80)/trs80_console_asm.asm $(T80)/nio_glue.asm

all: $(BUILD)/FUJIBLOG.CMD

$(BUILD)/%.o: %.c
	@mkdir -p $(BUILD)
	$(ZCC) -c -o $@ $<

$(APP:%=$(BUILD)/%.o): $(wildcard src/*.h)

# crt0.asm and trimbss.sh come from nio-config: same 3000h load address, stack below D000h, bss cut from the file.
$(BUILD)/fujiblog.bin: $(OBJS) $(ASMSRC)
	$(ASM) -o$@ $(NIO_CONFIG)/trs80/crt0.asm $(OBJS) $(ASMSRC)
	$(NIO_CONFIG)/trs80/trimbss.sh fujiblog

$(BOOT_4P)/build/nioclient_config.hex:
	$(MAKE) -C $(BOOT_4P) build/nioclient_config.hex

$(BUILD)/FUJIBLOG.CMD: $(BUILD)/fujiblog.bin $(BOOT_4P)/build/nioclient_config.hex tools/mkcmd.py
	python3 tools/mkcmd.py $(BOOT_4P) $(BUILD)/fujiblog.bin $(BOOT_4P)/build/nioclient_config.hex $@

mame-smoke: $(BUILD)/FUJIBLOG.CMD
	python3 tools/mame_smoke.py

clean:
	rm -rf $(BUILD)

.PHONY: all clean mame-smoke
