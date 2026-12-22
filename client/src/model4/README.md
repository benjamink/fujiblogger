# FujiBlogger for the TRS-80 Model 4/4P

LS-DOS 6.3, with a FujiNet on the RS-232 port. There are two builds of the same program, one for each
kind of FujiNet, made the same way as fujinet-battleship's and fujinet-fujitzee's Model 4 ports:

- **fujinet-nio** (`FUJINET=nio`, the default): a [fujinet-nio](https://github.com/fujinet-nio/fujinet-nio)
  at 19200 baud, 8 data bits, odd parity, as [boot-trs80-4p](https://github.com/fujinet-nio/boot-trs80-4p)
  sets it up: LS-DOS booted from the FujiNet with no floppy, or from a floppy.
- **FujiNet** (`FUJINET=fujinet`): a FujiNet running fujinet-firmware's RS-232 build, at 19200 baud,
  8 data bits, no parity. LS-DOS boots from a floppy or hard disk, and the program has the serial port
  to itself.

**Status: early port. Verified in MAME (`trs80m4p`) with both builds, and on a real 4P with the fujinet-nio build (an ESP32 RS-232 fujinet-nio, HTTPS server): every menu item: the post list, reading, writing, editing, publishing and deleting posts, Stats, the
network test, and settings kept across restarts. The FujiNet build has not been run on a real 4P yet.**

| Menu item | State |
|---|---|
| 1. New Post | done: title and category, then the text in the editor (below); F1 saves it as a draft |
| 2. Edit Posts | done (up to 20 posts; `*` marks published). ENTER or **R** opens a post for reading (its Markdown word-wrapped to 78 columns, scrolled with Up/Down and SHIFT+Up/Down, the first 8K shown), **E** for editing, **P** publishes or unpublishes it, **D** deletes it (after Y/N). With a post open, **E** edits its text, **T** its title and category and then the text, and **P** and **D** work as in the list; saving or leaving the editor comes back to reading. Posts over 8K, or whose title or category is longer than 70 / 30 characters, can be read but not edited |
| 3. Stats | done: posts, categories and average size, posts each month of the year and each category as bars |
| 4. Network Status | done (`T` pings the server and checks the API key) |
| 5. Configuration | done (server URL and API key, in the same appkeys the Apple II client uses) |

## Keys

The 4P has no ESC or TAB key: **BREAK** goes back or cancels, **Up/Down** move, **ENTER** chooses, digits
pick a menu item directly, **Q** quits. In a text field, **Left** deletes the last character and
**SHIFT+Left** clears it.

In the editor (New Post, Edit Posts), typing inserts. CLEAR on its own sends LS-DOS nothing, and Left sends the same
code as Backspace, so:

| Key | |
|---|---|
| Arrows | move |
| SHIFT+Left / SHIFT+Right | start / end of the line |
| SHIFT+Up / SHIFT+Down | a page up / down |
| SHIFT+CLEAR | delete the character before the cursor |
| CTL+D | delete the character under the cursor |
| ENTER | new line |
| F1 | save |
| BREAK | leave (asks first if the text changed) |
| F2 | publish or unpublish the post, without saving the text (Edit Posts) |
| CTL+R | delete the post, after Y/N (Edit Posts) |
| F3 | these keys |

A post holds up to 8K. The text is word-wrapped to 78 columns as in the viewer. Keys that are already
waiting are handled before the screen is redrawn, and a redraw stops for a key, because LS-DOS only sees
a key while it is held down.

## The code

The menus, the post viewer, the editor and the settings are in `src/shared/` (`app.c`, `doc.c`, `editor.c`,
`settings.c`), shared with the MS-DOS client (`src/msdos/README.md`) and any other machine. They see the 4 through `src/model4/platform.h`: the 80x24
layout, logical keys (`K_BACK` is BREAK, `K_SAVE` F1, and so on) and their names for key help, the
keyboard poll and the character mapping (`plat.c`), and nio-config's console and widgets. `ui.c` draws
the frame and holds the editor's help screen.

The splash screen (the logo in 2x3 block graphics and the version, until a key is pressed or for about 3
seconds) is `src/shared/splash.c` with `splash/`, drawn by `client/splash/gen_text.py`
(`python3 splash/gen_text.py model4` previews it).

## Building

From `client/`:

    make model4                                   # r2r/model4/FUJIBLOG.CMD, for fujinet-nio
    make model4 LSDOS_DSK=/path/to/L631NEW.DSK    # and r2r/model4/fujiblog.img
    make model4 FUJINET=fujinet                   # r2r/model4-fujinet/FUJIBLOG.CMD, for FujiNet

Needs z88dk (`zcc`, `z88dk-z80asm`), python3 and git, and sjasmplus for the fujinet-nio build.
`support/model4/build.sh` fetches checkouts at pinned commits into `_cache/model4/`; `NIO_CONFIG=<dir>`,
`NIO_LIB=<dir>`, `BOOT_4P=<dir>` and `FN_LIB=<dir>` use local ones instead.

Both builds:

- **nio-config**: the 80x24 console over LS-DOS's `@VDCTL`/`@KEY` and its list and text-field widgets
  (`src/platform/trs80/`). They do not depend on the kind of FujiNet.

For fujinet-nio:

- **fujinet-nio-lib**: its headers, and the legacy appkey calls (`src/legacy/`) that keep the settings in
  `persist:///FujiNet/*.key`, as fujinet-lib's appkeys do on other machines.
- **boot-trs80-4p**: `nioclient`, the Z80 FujiNet client that FMOUNT, FUJIDRV and CONFIG use. It is
  assembled for D000h and goes into FUJIBLOG/CMD as a second segment.

For FujiNet:

- **fujinet-lib**: its FujiBus calls (`bus/fujiversal/`), network and appkey calls (`common/`), compiled
  into a library so only what the program calls is linked. fujinet-lib has no Model 4 platform: the build
  gives the 4 the Model II's settings in a copy of `fujinet-platform.h`, and `src/model4/fujinet/portio.c`
  (from fujinet-fujitzee) drives the 4's UART.

These repositories are GPL-3.0, and the binaries link their code.

`fujiblog.img` is an LS-DOS data disk holding only FUJIBLOG/CMD, as a raw 256-byte-sector image, made from
LS-DOS 6.3.1's own disk (`L631NEW.DSK`). For fujinet-nio, put it in the FujiNet's `host:/images/` and:

    FUJIDRV :1                                    (unless the drive already has the driver)
    FMOUNT :1 host:/images/fujiblog.img SS=256
    FUJIBLOG

For FujiNet, copy FUJIBLOG/CMD to an LS-DOS disk and run `FUJIBLOG`.

## How it talks to the server

`src/shared/net.h` is all the program uses: open a GET or PUT, write a body, wait for the result, read JSON
fields, close, and appkeys. `src/shared/nio_net.c` and `fujinet/net.c` implement it.

- **fujinet-nio** (`src/shared/nio_net.c`): the NetworkDevice (`0xFD`, fujinet-nio
  `docs/network_device_protocol.md`) written out by hand over fujinet-nio-lib's `fn_raw_call`, which
  `nio/net.c` sends through nioclient's `nio_request` at D003h. JSON fields come from
  TranslateConfigure on the open request, then Read. The FujiNet keeps the body for repeated queries,
  **but only if nothing read the raw body first**. The HTTP status comes from Info. Bodies go 512 bytes a
  packet.
- **FujiNet** (`fujinet/net.c`): fujinet-lib's `network_open`, `network_write`, `network_status`,
  `network_json_parse`/`network_json_query` and `network_close` on `N:<url>`. The firmware reports HTTP
  errors as its own codes (401/403 as 212, 404 as 170, no connection as 207); `net_result()` maps them.
  `network_json_query` cannot be told the buffer size, so JSON values must stay under 256 bytes
  (`NET_JSON_MIN`).
- Settings are appkeys creator BEE5h, app 1 (key 0 the server URL, key 1 the API key), as on the Apple II;
  a value is at most 64 bytes. Reading a missing key through fujinet-lib can succeed with a length and no
  text, so the value is cut at its first NUL (the Apple II client checks the same way).
- A post's text comes from `/api/posts/<id>/body?offset=&len=` as plain text, 480 characters a request
  (the server counts characters, not bytes), as the Apple II client fetches it; a short slice is the last.
  The 4's character set is ASCII (80h-BFh are block graphics), so other characters show as `?`.
- Saving sends the title and category with no text, `PUT /api/posts` for a new post (a draft) or
  `PUT /api/posts/<id>` for an edited one (which empties its text), then the text 512 bytes a request
  through `PUT /api/posts/<id>/append` as `<seq>\n<text>`, as the Apple II client does; the server ignores
  a chunk it already has. If a save stops part way, the post has the start of the text, and F1 sends the
  rest (or, if the text before that point was changed, starts again on the same post).
- Publishing is `PUT /api/posts/<id>/publish` with `{"published":…}`, deleting `PUT /api/posts/<id>/delete`,
  stats `GET /api/stats` (no key needed).
- The API key goes in `?key=` in both builds.
- In both builds interrupts are off during an exchange (the UART has no FIFO).

## Memory

LS-DOS loads programs at 3000h. The program, its data, bss and stack fit in 3000h-CFFFh in both builds;
the fujinet-nio build puts nioclient at D000h-DFFFh. `support/model4/mkcmd.py` fails the build if less
than 512 bytes of stack would remain below D000h, and prints what is free (about 370 bytes for fujinet-nio
and 1.2K for FujiNet at present: the 8K post and its two 1.6K tables of line starts take much of the space).

The splash screen is a small program of its own, linked at A000h and stored in FUJIBLOG/CMD as another
segment. That is inside the main program's bss: `crt0.asm` calls it and then clears bss over it, so it takes
none of the memory above. `mkcmd.py` checks that it lies inside bss.

## Testing in MAME

    make model4-smoke                    # fujinet-nio
    make model4-smoke FUJINET=fujinet    # FujiNet

`support/model4/mame_smoke.py` starts the server from `../server` (uv) with a test key and two posts,
boots LS-DOS in MAME with FUJIBLOG/CMD on the disk, attaches the FujiNet to MAME's serial port, and
drives configuration, a post list refused for want of a key, the post list, reading a long post
(several requests, a wrapped paragraph, a non-ASCII character), writing a new post in the editor (typed a
key at a time at a quick typist's pace, with deletions both ways, saved in two `/append` requests and
checked byte for byte on the server), editing its title and text, publishing and deleting it, Stats,
Network Status, and a
restart that reads the saved settings back. The FujiNet is the fujinet-nio POSIX build
(`fujibus-rs232-debug`, `NIO_BIN`) or fujinet-firmware's PC build for RS-232 (`FUJINET_TARGET=RS232`,
`FN_DIST`, run with `[Serial] port=<pty>`, `baud=19200` and `[BOIP] enabled=0`; MAME's pty is switched
to no parity for it). It runs boot-trs80-4p's MAME script from a copy that reads commands every 3
frames rather than 30, and the editor is typed into as a person types: one key at a time, each held
for 12 frames (MAME's natural keyboard holds its keys too briefly; LS-DOS sees a key only while it is
held). It needs mame, uv, and the LS-DOS image and 4P ROMs in a boot-trs80-4p checkout
(`BOOT_4P`, default the fujinet-nio workspace's). `MAME4P_WINDOW=1` shows the emulator.
