# Official name: FujiBlogger
# ProDOS filenames are limited to 15 characters (A-Z, 0-9, period only).
# "FUJIBLOGGER.SYSTEM" = 18 chars — exceeds the limit.
# The binary is therefore kept as "FUJIBLOG" → "FUJIBLOG.SYSTEM" (15 chars exactly).
PRODUCT = fujiblog
VERSION = 0.0.2
PLATFORMS += apple2

# You can run 'make <platform>' to build for a specific platform,
# or 'make <platform>/<target>' for a platform-specific target.
# Example shortcuts:
#   make coco        → build for coco
#   make apple2/disk → build the 'disk' target for apple2

# SRC_DIRS may use the literal %PLATFORM% token.
# It expands to the chosen PLATFORM plus any of its combos.
SRC_DIRS = src src/%PLATFORM%

# FUJINET_LIB can be
# - a version number such as 4.10.0
# - a directory which contains the libs for each platform
# - a zip file with an archived fujinet-lib
# - a URL to a git repo
# - empty which will use whatever is the latest
# - undefined, no fujinet-lib will be used
FUJINET_LIB = 4.10.0

# HIRESTXT_LIB can be
# - a version number such as 0.5.0.2
# - a directory which contains the built library
# - a URL to a git repo
# - empty which will use whatever is the latest
# - undefined, no hirestxt-mod will be used
# Only used for coco/dragon builds.
#HIRESTXT_LIB =

# Define extra dirs ("combos") that expand with a platform.
# Format: platform+=combo1,combo2
PLATFORM_COMBOS = \
  c64+=commodore \
  atarixe+=atari \
  msxrom+=msx \
  msxdos+=msx \
  adam_cpm+=adam

# Use a project-local linker config that raises __HIMEM__ from $9600 to $B000.
# The Apple IIc has RAM to $BEFF; the stock limit targets 48 KB machines.
LDFLAGS += -C apple2-fujiblog.cfg
CFLAGS  += -DVERSION=\"$(VERSION)\"

SPLASH_BIN = build/apple2/splash.a2s

include mekkogx/toplevel-rules.mk

# ── Splash build rules ────────────────────────────────────────────────────────

SPLASH_LOGO_HGR = splash/logo.hgr
SPLASH_ASM      = splash/splash_crt0.s splash/logo.s
SPLASH_CSRC     = splash/splash_main.c
CC65_LIB        = /usr/share/cc65/lib
VERSION_STAMP   = build/apple2/version.stamp

$(SPLASH_LOGO_HGR): splash/gen_hgr.py splash/fujiblogger-logo.png
	python3 $< splash/fujiblogger-logo.png $@

build/apple2:
	mkdir -p $@

# Version stamp: rewritten only when VERSION actually changes, so the splash
# (which bakes VERSION into splash_main.c via -DVERSION) is rebuilt on a bump.
.PHONY: force_version_stamp
$(VERSION_STAMP): force_version_stamp | build/apple2
	@printf '%s' '$(VERSION)' | cmp -s - $@ 2>/dev/null || printf '%s' '$(VERSION)' > $@

$(SPLASH_BIN): $(SPLASH_ASM) $(SPLASH_CSRC) $(SPLASH_LOGO_HGR) apple2-splash.cfg $(VERSION_STAMP) | build/apple2
	ca65 -t apple2 -o build/apple2/splash_crt0.o splash/splash_crt0.s
	ca65 -t apple2 -o build/apple2/logo.o       splash/logo.s
	cc65 -t apple2 -DVERSION=\"$(VERSION)\" -o build/apple2/splash_main.asm splash/splash_main.c
	ca65 -t apple2 -o build/apple2/splash_main.o build/apple2/splash_main.asm
	ld65 -C apple2-splash.cfg -o $@ \
	    build/apple2/splash_crt0.o \
	    build/apple2/logo.o \
	    build/apple2/splash_main.o \
	    $(CC65_LIB)/apple2.lib

# The Model 4's and MS-DOS's splash logo, in their block graphics (shown by src/shared/splash.c)
src/model4/splash/splash_art.c: splash/gen_text.py
	python3 $< model4 $@

src/msdos/splash_art.c: splash/gen_text.py
	python3 $< msdos $@

# If you need to add extra platform-specific steps, do it below:
#   coco/r2r:: coco/custom-step1
#   coco/r2r:: coco/custom-step2
# or
#   apple2/disk: apple2/custom-step1 apple2/custom-step2

# TRS-80 Model 4/4P (LS-DOS 6.3), with a FujiNet on the RS-232 port:
#   make model4                  fujinet-nio: r2r/model4/FUJIBLOG.CMD, and
#                                fujiblog.img (a data disk holding it) given
#                                LSDOS_DSK=<L631NEW.DSK>
#   make model4 FUJINET=fujinet  FujiNet's RS-232 firmware: r2r/model4-fujinet/
# Not a mekkogx platform, so not in PLATFORMS: fujinet-lib has no Model 4 bus
# (src/model4/fujinet/ supplies one), the nio build uses fujinet-nio-lib, and
# both link their own LS-DOS start-up at 3000h. support/model4/build.sh fetches
# its checkouts (NIO_CONFIG=, NIO_LIB=, BOOT_4P=, FN_LIB=<dir> use local ones);
# see src/model4/README.md.
.PHONY: model4 model4-smoke

model4: src/model4/splash/splash_art.c
	FUJINET=$(or $(FUJINET),nio) ./support/model4/build.sh

# Drives the built program in MAME against a local server (src/model4/README.md)
model4-smoke: model4
	FUJINET=$(or $(FUJINET),nio) python3 support/model4/mame_smoke.py

# MS-DOS 3.3+ on an 8086, with a FujiNet on a serial port:
#   make msdos [BAUD=19200]   fujinet-nio: r2r/msdos/FUJIBLOG.EXE (drives COM1/COM2 itself, BAUD 8N1),
#                             FUJIBLF5.EXE (through FUJINET.SYS on INT F5h), and
#                             fujiblog-360k.img / fujiblog-720k.img holding both
#   make msdos FUJINET=fujinet   FujiNet's RS-232 firmware: r2r/msdos-fujinet/FUJIBLOG.EXE
#                             (through the firmware's FUJINET.SYS on INT F5h), and disks of it
# Not a mekkogx platform either: Open Watcom (WATCOM=<dir>, default /opt/watcom) and
# fujinet-nio-lib's msdos-serial and msdos-f5 transports, or fujinet-lib. support/msdos/build.sh
# fetches the library (NIO_LIB=<dir>, FN_LIB=<dir> use local ones).
.PHONY: msdos msdos-smoke

msdos: src/msdos/splash_art.c
	FUJINET=$(or $(FUJINET),nio) BAUD=$(or $(BAUD),19200) ./support/msdos/build.sh

# Drives both EXEs in QEMU (MS-DOS 6.22 floppy, DOS_FLOPPY=; and 3.30a, DOS33_FLOPPY=) against a local server and the
# POSIX fujinet-nio (NIO_BIN=), or FUJIBLOG.EXE and fujinet-firmware's PC build (FN_DIST=); exits 77 when one is missing (support/msdos/qemu_smoke.py)
msdos-smoke: msdos
	FUJINET=$(or $(FUJINET),nio) python3 support/msdos/qemu_smoke.py
