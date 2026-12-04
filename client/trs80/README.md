# FujiBlogger for the TRS-80 Model 4/4P

A FujiBlogger client for a Model 4/4P running LS-DOS 6.3.1, talking to a
[fujinet-nio](https://github.com/fujinet-nio/fujinet-nio) over RS-232 (19200 baud, 8O1). It uses the
same server API as the Apple II client.

**Status: early port, verified in MAME (`trs80m4p`) against the fujinet-nio POSIX build; not yet run on a
real 4P.**

| Menu item | State |
|---|---|
| 1. List Posts | done (up to 20 posts; `*` marks published) |
| 2-6. New / Edit / Publish / Delete / Stats | not yet |
| 7. Network Status | done (`T` pings the server and checks the API key) |
| 8. Configuration | done (server URL and API key, saved in the FujiNet app store, namespace `fujiblogger`) |

## Keys

The 4P has no ESC or TAB key: **BREAK** goes back or cancels, **Up/Down** move, **ENTER** chooses, digits
pick a menu item directly, **Q** quits. In a text field, **Left** deletes the last character and
**SHIFT+Left** clears it.

## Building

Needs z88dk (sccz80) and checkouts of the fujinet-nio pieces it builds on: nio-config (console,
widgets, serial glue, `crt0.asm`), fujinet-nio-lib (app-store client) and boot-trs80-4p (the serial
client `nioclient_config` loaded at D000h, and the `/CMD` builder). By default they are taken from
`~/dev/fujinet-nio-workspace`; override `NIO_WORKSPACE`, or `NIO_CONFIG`, `NIO_LIB`, `BOOT_4P` one by one.

    make            # build/FUJIBLOG.CMD

Copy `FUJIBLOG/CMD` to the LS-DOS disk the 4P boots from and run `FUJIBLOG`.

Those repositories are GPL-3.0, and the binary links their code.

## How it talks to the server

`src/nionet.c` is a small HTTP client for the fujinet-nio NetworkDevice (`0xFD`, see fujinet-nio
`docs/network_device_protocol.md`), sent through `fn_raw_call` over the assembly serial client.
fujinet-nio-lib's own `fn_open`/`fn_read` need a packet transport the 4P build does not have.

- JSON fields are picked out by the FujiNet: open the request, then `net_query("/0/title")` and
  `net_read()`, as often as needed. The FujiNet keeps the body for repeated queries, but **only if
  nothing has read the raw body first**.
- A missing JSON field reads as an empty string, so check `net_http_status()` before trusting an empty
  result (a 401 also gives empty fields).
- The API key goes in `?key=`, as for the Apple II. Unlike the IWM firmware, fujinet-nio sends each PUT
  once and can send request headers, so the server's duplicate-PUT handling is not needed here (it is
  harmless).
- Request and response bodies go 512 bytes per packet; a longer body is several writes or reads.

## Memory

The program loads at 3000h and must end below D000h (the serial client). `trimbss.sh` (from
nio-config) reports the headroom on every build.

## Testing in MAME

    make mame-smoke

Starts the server from `../../server` (uv) with a test key and two posts, boots LS-DOS in MAME with
`FUJIBLOG/CMD` on the disk, attaches the fujinet-nio POSIX build (`fujibus-rs232-debug`, `NIO_BIN`)
to MAME's serial port, and drives configuration, the post list, Network Status and a restart that
reads the saved settings back. It needs mame, uv, and the LS-DOS image and 4P ROMs in the
boot-trs80-4p checkout. `MAME4P_WINDOW=1` shows the emulator.
