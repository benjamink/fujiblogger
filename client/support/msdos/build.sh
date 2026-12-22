#!/bin/sh
# build.sh -- FujiBlogger for MS-DOS, talking to a fujinet-nio. Run by `make msdos` from client/.
#
#   r2r/msdos/FUJIBLOG.EXE         drives the FujiNet on COM1/COM2 itself (fujinet-nio-lib's
#                                  msdos-serial), at BAUD baud 8N1 (default 19200)
#   r2r/msdos/FUJIBLF5.EXE         through FUJINET.SYS (NIO) on INT F5h (its msdos-f5)
#   r2r/msdos/fujiblog-360k.img    a 360K and a 720K FAT disk holding both and README.TXT
#   r2r/msdos/fujiblog-720k.img
#
# The program is src/shared/ (menus, posts, the editor: the same on every machine) over
# src/msdos/ (platform.h: the screen, keys and start-up).
#
# Needs Open Watcom (WATCOM=<dir>, default /opt/watcom), mtools, python3 and git.
# fujinet-nio-lib is fetched into _cache/msdos/ at the Model 4's revision unless given:
#   NIO_LIB=<dir>    fujinet-nio-lib     (the transports, the legacy appkey calls, headers)
set -eu

BAUD=${BAUD:-19200}
case $BAUD in
  ''|*[!0-9]*) echo "build.sh: BAUD=$BAUD: a number" >&2; exit 1 ;;
esac
if [ "$BAUD" -eq 0 ] || [ $((115200 % BAUD)) -ne 0 ]; then
  echo "build.sh: BAUD=$BAUD: must divide 115200 (e.g. 9600, 19200, 38400, 57600, 115200)" >&2
  exit 1
fi
DIVISOR=$((115200 / BAUD))

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"

CACHE=_cache/msdos
OBJ=build/msdos
OUT=r2r/msdos

# The Model 4's fujinet-nio-lib revision, so both machines build the same library
NIO_LIB_URL=https://github.com/fujinet-nio/fujinet-nio-lib.git
NIO_LIB_REV=$(sed -n 's/^NIO_LIB_REV=//p' support/model4/build.sh)

WATCOM=${WATCOM:-/opt/watcom}
INCLUDE=$WATCOM/h
PATH=$WATCOM/binl64:$PATH
export WATCOM INCLUDE PATH

need() { command -v "$1" >/dev/null 2>&1 || { echo "build.sh: $1 not found ($2)" >&2; exit 1; }; }
need wcc "Open Watcom: set WATCOM="
need wlink "Open Watcom: set WATCOM="
need wlib "Open Watcom: set WATCOM="
need mformat "mtools"
need mcopy "mtools"
need python3 ""
need git ""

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

if [ -z "${NIO_LIB:-}" ]; then
  NIO_LIB=$CACHE/fujinet-nio-lib
  fetch "$NIO_LIB" "$NIO_LIB_URL" "$NIO_LIB_REV"
fi
NIO_LIB=$(cd "$NIO_LIB" && pwd)

# fujinet-nio-lib's own make, its objects and archives kept in build/msdos/. Its make doesn't
# notice a changed define, so the defines are kept beside the objects and a change rebuilds them all;
# the serial backend's are per baud rate, so switching BAUD back and forth doesn't.
# nio_lib <target> <dir> [defines]: $OBJ/<dir>/fujinet-nio-<target>.lib
nio_lib() {
  if [ "$(cat "$OBJ/$2/defines" 2>/dev/null)" != "${3:-}" ]; then
    rm -rf "${OBJ:?}/$2"
    mkdir -p "$OBJ/$2"
    printf '%s\n' "${3:-}" > "$OBJ/$2/defines"
  fi
  make --no-print-directory -s -C "$NIO_LIB" -f makefiles/build.mk TARGET="$1" PROGRAM=fujinet-nio \
    OBJDIR="$ROOT/$OBJ/$2/obj" BUILDDIR="$ROOT/$OBJ/$2" TARGET_CFLAGS="${3:-}" lib >/dev/null
}
# FN_SESSION_READ_POLL_TIMEOUT: the stream transport waits for a reply (5 s) in polls of this many
# ms, but msdos-serial times a poll in BIOS ticks: 10 ms rounds up to one 55 ms tick and the wait
# to 55 s. 110 ms is two ticks a poll (110-165 ms), so about 46 polls: 5-8 s.
nio_lib msdos-serial "nio-serial-$BAUD" "-DFN_MSDOS_BAUD_DIVISOR=$DIVISOR -DFN_SESSION_READ_POLL_TIMEOUT=110"
nio_lib msdos-f5 nio-f5
SERIAL_LIB=$OBJ/nio-serial-$BAUD/fujinet-nio-msdos-serial.lib
F5_LIB=$OBJ/nio-f5/fujinet-nio-msdos-f5.lib

CFLAGS="-0 -ms -bt=dos -os -zq -i=src/shared -i=src/msdos -i=$OBJ -i=$NIO_LIB/include"

# build <name> <dir> <library> [defines]: the program as $OUT/<name>.EXE
build() {
  name=$1 dir=$OBJ/$2 lib=$3
  shift 3
  mkdir -p "$dir"
  objs=""
  for c in src/shared/*.c src/msdos/*.c; do
    o=$dir/$(basename "${c%.c}").obj
    wcc $CFLAGS "$@" -fo="$o" "$c"
    objs="$objs file $o"
  done
  wlink option quiet system dos option stack=4096 option map="$dir/$name.map" \
    name "$OUT/$name.EXE" $objs library "$lib"
}
build FUJIBLOG fujiblog "$SERIAL_LIB"
# FUJINET.SYS carries 512 bytes of payload each way, NetworkDevice headers included
build FUJIBLF5 fujiblf5 "$F5_LIB" -DFB_F5 -DNIO_CHUNK=496

for exe in FUJIBLOG FUJIBLF5; do
  echo "$exe.EXE: $(python3 -I support/msdos/memreq.py "$OUT/$exe.EXE")"
done

# README.TXT with the baud rate filled in and DOS line endings
sed -e "s/@BAUD@/$BAUD/" -e 's/$/\r/' src/msdos/README.TXT > "$OBJ/README.TXT"

# disk <size in K>: $OUT/fujiblog-<size>k.img
disk() {
  img=$OUT/fujiblog-$1k.img
  rm -f "$img"
  dd if=/dev/zero of="$img" bs=1024 count="$1" status=none
  mformat -i "$img" -f "$1" -v FUJIBLOG ::
  mcopy -i "$img" "$OUT/FUJIBLOG.EXE" "$OUT/FUJIBLF5.EXE" "$OBJ/README.TXT" ::
}
disk 360
disk 720
