# FujiBlogger for MS-DOS

MS-DOS 3.3 or later, an 8086 or better, 640 KB, and a FujiNet on a serial port. The same menus, post viewer
and editor as the TRS-80 Model 4P client (`src/shared/`), in an 80x25 text screen.

**Status: early port. Verified in QEMU on MS-DOS 6.22 and on AT&T MS-DOS 3.30a (`make msdos-smoke`): every
menu item with FUJIBLF5.EXE, and the post list with FUJIBLOG.EXE. Not yet run on real hardware (an AT&T
6300, a PS/2 Model 30 286).**

There are two builds, one for each kind of FujiNet:

- **fujinet-nio** (`make msdos`, the default): the two programs below.
- **FujiNet** (`make msdos FUJINET=fujinet`): a FujiNet running fujinet-firmware's RS-232 build. One program;
  see [FujiNet firmware](#fujinet-firmware).

A program from one build does not work with the other's FujiNet or `FUJINET.SYS`.

## The two programs (fujinet-nio)

| Program | Talks to the FujiNet |
|---|---|
| `FUJIBLOG.EXE` | itself, on COM1 (`/COM2` for COM2). No driver needed; refuses to start when `FUJINET.SYS` is loaded (it would fight the driver for the port) |
| `FUJIBLF5.EXE` | through fujinet-nio's `FUJINET.SYS` (the NIO build) on INT F5h. Refuses to start without it |

Use FUJIBLF5 when `FUJINET.SYS` is already loaded from CONFIG.SYS and has the serial port (for FujiNet disk
drives, say), FUJIBLOG when it is not.

Switches:

| Switch | |
|---|---|
| `/M` | monochrome: no colours, whatever the display |
| `/C` | colour, even in mode 2 (80x25 black and white) |
| `/S` | no snow on an IBM CGA (slower drawing) |
| `/COM2` | the FujiNet is on COM2 (FUJIBLOG.EXE only) |

Set the server URL and the API key under 5. Configuration. They are kept on the FujiNet, in the same appkeys
as the other clients (creator BEE5h, app 1, key 0 the URL, key 1 the API key).

## Serial port

FUJIBLOG.EXE runs the port at 8 data bits, no parity, 1 stop bit, at the speed given when it was built:
`make msdos BAUD=9600` (default 19200). **It has to match the FujiNet's serial settings.** The Model 4P
setup uses 19200 baud 8O1 (odd parity), so a FujiNet shared with a 4P needs its settings changed, or a
second one. FUJIBLF5.EXE uses whatever `FUJINET.SYS` was set up with.

## FujiNet firmware

`r2r/msdos-fujinet/FUJIBLOG.EXE` goes through the firmware's `FUJINET.SYS`
([fujinet-msdos](https://github.com/FujiNetWIFI/fujinet-msdos)) on INT F5h, and refuses to start without it,
or beside fujinet-nio's. There is no build that drives the COM port itself. The driver sets the port and speed
(COM1, 115200 baud, unless its CONFIG.SYS line has `FUJI_PORT=` or `FUJI_BPS=`), so `BAUD=` and `/COM2` do not
apply. The driver only stays loaded if a FujiNet answers while CONFIG.SYS runs.

The settings are the same appkeys. The firmware keeps them on its SD card (`/FujiNet/bee50100.key` and
`bee50101.key`), so without a card they are not saved.

- With no FujiNet answering, each request takes about 45 s to fail (the driver waits 15 s, three times). Once
  one has, nothing more is sent until the next request. At start-up the program asks once, before the splash
  screen, and then opens the main menu.
- The driver gives the same "error" for a FujiNet that refused and one that is not there; the program tells
  them apart by the time it took (`driver_gave_up`).
- `src/msdos/fujinet/net.c` is `net.h` over fujinet-lib. The firmware holds a PUT whose body was simply
  written until the channel closes, and its reply is lost, so the body is sent in the channel's "set data" mode
  (as `network_http_post` does). JSON values must stay under 256 bytes (`NET_JSON_MIN`).

**Status: every menu item verified in QEMU, on FreeDOS built for the 8086, with fujinet-firmware's PC build
for RS-232. Not yet run on MS-DOS, nor on real hardware.**

## Keys

| Key | |
|---|---|
| Esc | back, cancel |
| Enter | choose, new line in the editor |
| Arrows | move |
| PgUp / PgDn | a page up / down |
| Home / End | start / end of the line |
| Backspace / Del | delete before / under the cursor |
| F2 or Ctrl+S | save |
| F3 / F4 | while editing a post: publish or unpublish / delete it |
| F1 | help (in the editor, these keys) |
| Ctrl+Y | clear a text field |

**2. Edit Posts** lists the posts, and Enter opens one for reading. With it open, **E** edits its text, **T**
its title and category and then the text, **P** publishes or unpublishes it and **D** deletes it (after Y/N).
**E**, **P** and **D** work in the list too.
Saving or leaving the editor comes back to reading. Publishing does not save the text being edited.

Digits pick a menu item directly, **Q** quits. Keys of 80h and up (Alt+numpad) are ignored, because the
server expects UTF-8. Accented letters in posts show as CP437 where CP437 has them, and as `?` where not.
Ctrl+C and Ctrl+Break are ignored.

## Display

The program picks its colours from the BIOS video mode: mode 7 (MDA, Hercules) and mode 2 are mono (bold,
reverse and underline), mode 3 is colour. `/M` and `/C` override that. **On a monochrome monitor, use
`/M`**: an AT&T 6300 with its monochrome monitor usually runs mode 3, so it gets the colours by default. The 43 and 50 line EGA/VGA screens
are put back to 25 lines (the current mode set again, so a mono display stays mono) and restored on exit,
and the mode is put back on exit.

## Splash screen

The program starts with the logo in CP437 half blocks and line characters, and the version, until a key is
pressed or for 3 seconds. `src/shared/splash.c` shows it; `splash/gen_text.py` draws it into `splash_art.c`
(`python3 splash/gen_text.py msdos` previews it).

## Network

- With no FujiNet answering, an error appears after about 45 s with FUJIBLF5 (`FUJINET.SYS` waits its default
  15 s, three tries; put `FUJI_NET_TIMEOUT_MS=` and `FUJI_NIO_RETRIES=` on its CONFIG.SYS line to shorten
  that) and after about 8 s with FUJIBLOG (fujinet-nio-lib's 5 s reply timeout). FUJIBLOG used to take
  55 s: msdos-serial times each 10 ms poll of that wait in 55 ms BIOS ticks, so `build.sh` builds the library
  with `-DFN_SESSION_READ_POLL_TIMEOUT=110` (two ticks a poll).
- At start-up the settings are read from the FujiNet. When the first read gets no answer the second is not
  tried, so with no FujiNet the main menu (Configuration, Quit) appears after one wait (and the splash screen): about 11 s with FUJIBLOG,
  about 45 s with FUJIBLF5 and the driver's defaults.
- The FUJIBLF5 build sends 496-byte NIO packets (`FUJINET.SYS` carries at most 512 bytes). The HTTP protocol
  is the same on every machine: 480-character slices of a post's text, 512-byte `/append` chunks, `?key=`.

## Memory

MS-DOS, the driver and the program, as `CHKDSK` reports them in the smoke test (of 640 KB):

| | MS-DOS 6.22 | MS-DOS 3.30a |
|---|---|---|
| FUJIBLF5.EXE + FUJINET.SYS | 164.3 KB | 150.5 KB |
| FUJIBLOG.EXE | 119.5 KB | 105.4 KB |

Each EXE needs about 50 KB to run (a 26 KB image and its `minalloc`); the FujiNet firmware's FUJIBLOG.EXE
about 44 KB, besides that `FUJINET.SYS` (not measured under MS-DOS).

## The code

`src/shared/` holds the menus, viewer, editor and settings (`app.c`, `doc.c`, `editor.c`, `settings.c`) and
the NIO transport (`nio_net.c`, `net.h`); `ui.h` is what they ask of a machine. Each machine supplies a
`platform.h`: here the 80x25 layout, the logical keys (`keys.c` maps scan codes), the CP437 characters
(`glyph.c`), the BIOS video mode and its choice of attributes (`vmode.c`, `video.c`, `console.h`), and the
frame and widgets (`ui.c`, `widgets.c`). `main.c` starts it up. The Model 4's are in `src/model4/`.

## Building

From `client/`:

    make msdos                    # r2r/msdos/FUJIBLOG.EXE and FUJIBLF5.EXE
    make msdos BAUD=9600          # FUJIBLOG.EXE at another speed
    make msdos FUJINET=fujinet    # r2r/msdos-fujinet/FUJIBLOG.EXE, for FujiNet firmware

It also writes `fujiblog-360k.img` and `fujiblog-720k.img` beside them: FAT disks with the EXEs and
README.TXT, and no `FUJINET.SYS`.

Needs Open Watcom (`/opt/watcom`, or `WATCOM=<dir>`), mtools, python3 and git. `support/msdos/build.sh`
fetches fujinet-nio-lib at the same pinned commit as the Model 4 build into `_cache/`; `NIO_LIB=<dir>` uses a
local checkout. With `FUJINET=fujinet` it fetches fujinet-lib instead (`FN_LIB=<dir>`). Both libraries are
GPL-3.0, so the EXEs that link them are covered by that licence.
FujiBlogger itself has no licence yet.

## Testing

    make -C tests/host            # the shared and DOS code, built with gcc

`test_fujinet_net` runs `fujinet/net.c` over a scripted fujinet-lib. The host tests need
fujinet-nio-lib's headers, from a `make model4` build, or `NIO_INC=<dir>`.

    make msdos-smoke

`support/msdos/qemu_smoke.py` starts the server from `../server` (uv) with a test key and two posts, and
the POSIX fujinet-nio (`NIO_BIN`, the `fujibus-tcp-debug` build) with QEMU's COM1 connected to it. It boots
copies of an MS-DOS 6.22 boot floppy (`DOS_FLOPPY`, whose CONFIG.SYS loads `FUJINET.SYS`) and of the AT&T
3.30a startup disk (`DOS33_FLOPPY`), with the EXE put on, types into QEMU and reads the text screen back.
It checks each menu item with FUJIBLF5, Ctrl+C and Ctrl+Break, the video mode on quit, Network Status with the
FujiNet stopped (Ctrl+Break pressed while it waits), that FUJIBLOG refuses to start beside `FUJINET.SYS`, the
list with FUJIBLOG, its "FujiNet not answering" within 20 s, and its start with nothing on COM1 (main menu
within 20 s, then Q); then prints the memory figures above. It exits 77 ("skipped") if
the 6.22 floppy, `NIO_BIN`, QEMU or mtools is missing. A missing 3.30a floppy skips only the 3.30a pass
("MS-DOS 3.30a not run"), and the run still ends in SMOKE OK. It takes about 5 minutes.

`make msdos-smoke FUJINET=fujinet` does the same with the FujiNet firmware's FUJIBLOG.EXE, fujinet-firmware's
PC build for RS-232 (`FN_DIST`, built with `./build.sh -p RS232`) and its `FUJINET.SYS` (`FN_DRIVER`, by default
the one in that checkout's `data/fs/msdos/autorun.img`), put on the floppy copies in place of theirs.
