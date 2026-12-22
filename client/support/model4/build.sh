#!/bin/sh
# build.sh -- FujiBlogger for the TRS-80 Model 4/4P under LS-DOS 6.3, talking to
# a FujiNet over the RS-232 port. Run by `make model4` from client/.
#
# FUJINET=nio (the default): a fujinet-nio, which may also have booted LS-DOS
#   r2r/model4/FUJIBLOG.CMD   the program, with the FujiNet client at D000h
#   r2r/model4/fujiblog.img   an LS-DOS data disk holding FUJIBLOG/CMD, for FMOUNT
#
# FUJINET=fujinet: a FujiNet with the RS-232 firmware (fujinet-firmware)
#   r2r/model4-fujinet/FUJIBLOG.CMD   the program, with fujinet-lib linked in
#   r2r/model4-fujinet/fujiblog.img   an LS-DOS data disk holding it
#
# The .img files are made only given LS-DOS 6.3.1's disk (below).
#
# The program is src/shared/ (menus, posts, the editor: the same on every machine)
# over src/model4/ (platform.h: the screen, keys and nio-config's console).
#
# Not a mekkogx platform: fujinet-lib has no Model 4 bus (src/model4/fujinet/
# supplies one, as in fujinet-battleship and fujinet-fujitzee), the nio build
# uses fujinet-nio-lib, and both link their own LS-DOS start-up
# (src/model4/crt0.asm) at 3000h.
#
# Needs z88dk (zcc, z88dk-z80asm), python3 and git, and for the nio build
# sjasmplus. Checkouts are fetched into _cache/model4/ unless given:
#   NIO_CONFIG=<dir> nio-config           (both: the 80x24 console and widgets)
#   NIO_LIB=<dir>    fujinet-nio-lib      (nio: the legacy appkey calls, headers)
#   BOOT_4P=<dir>    boot-trs80-4p        (nio: nioclient; both: the data disk)
#   FN_LIB=<dir>     fujinet-lib          (fujinet: FujiBus, network and appkeys)
# and LSDOS_DSK=<L631NEW.DSK> gives the LS-DOS disk fujiblog.img is made from.
set -eu

FUJINET=${FUJINET:-nio}
case $FUJINET in
  nio|fujinet) ;;
  *) echo "build.sh: FUJINET=$FUJINET: nio or fujinet" >&2; exit 1 ;;
esac

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"

CACHE=_cache/model4
if [ "$FUJINET" = nio ]; then
  OBJ=build/model4
  OUT=r2r/model4
else
  OBJ=build/model4-fujinet
  OUT=r2r/model4-fujinet
fi

NIO_CONFIG_URL=https://github.com/fujinet-nio/nio-config.git
NIO_CONFIG_REV=9b19ea715601f746405c0ed33b2e9d7275a6e26c
NIO_LIB_URL=https://github.com/fujinet-nio/fujinet-nio-lib.git
NIO_LIB_REV=4ec57e87055c342b697db8526620287b05b67197
BOOT_4P_URL=https://github.com/fujinet-nio/boot-trs80-4p.git
BOOT_4P_REV=78e21c36d8fe68939a0a3434ff0c80c5bc5b4965
FN_LIB_URL=https://github.com/FujiNetWIFI/fujinet-lib.git
FN_LIB_REV=7c2d96095fc6c38bfa159d1910a27cf0f63c077f

ZCCCFG=${ZCCCFG:-/usr/share/z88dk/lib/config}
export ZCCCFG

need() { command -v "$1" >/dev/null 2>&1 || { echo "build.sh: $1 not found ($2)" >&2; exit 1; }; }
need zcc "z88dk"
need z88dk-z80asm "z88dk"
need python3 ""

# fetch <dir> <url> <rev>: a checkout of url at rev in dir
fetch() {
  if [ ! -d "$1/.git" ]; then
    git clone --quiet "$2" "$1"
  fi
  if [ "$(git -C "$1" rev-parse HEAD)" != "$3" ]; then
    git -C "$1" fetch --quiet origin
    git -C "$1" checkout --quiet "$3"
  fi
}

mkdir -p "$CACHE" "$OBJ" "$OUT"

# The version, from the Makefile, for shared/splash.c
printf '#define VERSION "%s"\n' "$(sed -n 's/^VERSION = //p' Makefile)" > "$OBJ/version.h"

if [ -z "${NIO_CONFIG:-}" ]; then
  NIO_CONFIG=$CACHE/nio-config
  fetch "$NIO_CONFIG" "$NIO_CONFIG_URL" "$NIO_CONFIG_REV"
fi
T80=$NIO_CONFIG/src/platform/trs80

CFLAGS="+z80 -clib=classic -compiler=sccz80 -O3 -D__TRS80M4__ -Isrc/shared -Isrc/model4 -I$OBJ -I$T80"
OBJS=""
LIBS=""

# compile <source>...: objects into OBJS
compile() {
  for c in "$@"; do
    o=$OBJ/$(basename "${c%.c}").o
    zcc $CFLAGS -c -o "$o" "$c"
    OBJS="$OBJS $o"
  done
}

# The splash screen: a program of its own at A000h, where the main program's bss goes
# (src/model4/splash/entry.asm)
compile src/shared/splash.c src/model4/splash/*.c src/model4/plat.c "$T80/trs80_console.c"
cp src/model4/splash/entry.asm "$OBJ/splash_entry.asm"
cp "$T80/trs80_console_asm.asm" "$OBJ/trs80_console_asm.asm"
SPLASH=$OBJ/fujiblog-splash.bin
z88dk-z80asm -b -mz80 -m -r0xA000 -L"$ZCCCFG/../clibs/z80" -L"$ZCCCFG/../clibs" -lz80_clib -lndos -lz80_crt0 \
  -o"$SPLASH" "$OBJ/splash_entry.asm" $OBJS "$OBJ/trs80_console_asm.asm"
OBJS=""

# src/shared/ but splash.c, above, and nio_net.c, which only the nio build links
SHARED=$(ls src/shared/*.c | grep -v -e '/nio_net\.c$' -e '/splash\.c$')

if [ "$FUJINET" = nio ]; then
  need sjasmplus "https://github.com/z00m128/sjasmplus"
  if [ -z "${NIO_LIB:-}" ]; then
    NIO_LIB=$CACHE/fujinet-nio-lib
    fetch "$NIO_LIB" "$NIO_LIB_URL" "$NIO_LIB_REV"
  fi
  if [ -z "${BOOT_4P:-}" ]; then
    BOOT_4P=$CACHE/boot-trs80-4p
    fetch "$BOOT_4P" "$BOOT_4P_URL" "$BOOT_4P_REV"
  fi

  # The FujiNet client, assembled for D000h with its buffers up to DFFFh
  CLIENT=$OBJ/nioclient.bin
  sjasmplus --nologo --msg=err -I "$BOOT_4P/fujinet/z80" --raw="$CLIENT" \
    "$BOOT_4P/fujinet/z80/nioclient_config.asm"

  CFLAGS="$CFLAGS -I$NIO_LIB/include"
  compile $SHARED src/shared/nio_net.c src/model4/*.c "$T80/trs80_console.c" "$T80/ui_widgets.c" \
    src/model4/nio/*.c "$NIO_LIB"/src/legacy/*.c
else
  if [ -z "${FN_LIB:-}" ]; then
    FN_LIB=$CACHE/fujinet-lib
    fetch "$FN_LIB" "$FN_LIB_URL" "$FN_LIB_REV"
  fi
  CLIENT=-

  # fujinet-lib has no Model 4 entry; the 4 takes the Model II's settings,
  # which are those of FujiBus on a serial port
  mkdir -p "$OBJ/include" "$OBJ/fnlib"
  sed 's/^#elif defined(__TRS80M2__)$/#elif defined(__TRS80M2__) || defined(__TRS80M4__)/' \
    "$FN_LIB/include/fujinet-platform.h" > "$OBJ/include/fujinet-platform.h"
  grep -q '__TRS80M4__' "$OBJ/include/fujinet-platform.h" ||
    { echo "build.sh: no Model II entry in $FN_LIB/include/fujinet-platform.h" >&2; exit 1; }
  CFLAGS="$CFLAGS -I$OBJ/include -I$FN_LIB/include -Isrc/model4/fujinet"

  # fujinet-lib as a library, so only the calls the program makes are linked
  FNOBJS=""
  for c in "$FN_LIB"/common/*.c "$FN_LIB"/bus/fujiversal/*.c; do
    o=$OBJ/fnlib/$(basename "${c%.c}").o
    zcc $CFLAGS -c -o "$o" "$c"
    FNOBJS="$FNOBJS $o"
  done
  rm -f "$OBJ/fujinet.lib"
  z88dk-z80asm -x"$OBJ/fujinet.lib" $FNOBJS
  LIBS="-L$OBJ -lfujinet"

  compile $SHARED src/model4/*.c "$T80/trs80_console.c" "$T80/ui_widgets.c" src/model4/fujinet/*.c
fi

# -r0x3000: everything links at 3000h, crt0 first (assembled from copies, so
# their objects land in the build directory)
cp src/model4/crt0.asm "$OBJ/crt0.asm"
z88dk-z80asm -b -mz80 -m -r0x3000 \
  $LIBS -L"$ZCCCFG/../clibs/z80" -L"$ZCCCFG/../clibs" -lz80_clib -lndos -lz80_crt0 \
  -o"$OBJ/fujiblog.bin" "$OBJ/crt0.asm" $OBJS "$OBJ/trs80_console_asm.asm"

python3 -I support/model4/mkcmd.py "$OBJ/fujiblog.bin" "$OBJ/fujiblog.map" "$SPLASH" "$CLIENT" "$OUT/FUJIBLOG.CMD"

# The data disk starts from LS-DOS 6.3.1's own disk, which boot-trs80-4p uses
# but does not carry: LSDOS_DSK=<L631NEW.DSK>, or a BOOT_4P checkout that has
# it in images/lsdos631l-upstream/. It is made for both builds: fujinet-nio
# FMOUNTs it, and for FujiNet it is a disk to copy the program from.
if [ -z "${BOOT_4P:-}" ]; then
  BOOT_4P=$CACHE/boot-trs80-4p
  fetch "$BOOT_4P" "$BOOT_4P_URL" "$BOOT_4P_REV"
fi
DSK=${LSDOS_DSK:-$BOOT_4P/images/lsdos631l-upstream/L631NEW.DSK}
if [ -f "$DSK" ]; then
  python3 -I support/model4/mkimg.py "$BOOT_4P" "$DSK" "$OUT/fujiblog.img" "$OUT/FUJIBLOG.CMD"
else
  echo "No LS-DOS disk ($DSK): no $OUT/fujiblog.img. Set LSDOS_DSK, or copy FUJIBLOG.CMD over with SERIAL and trs80put.py"
fi
