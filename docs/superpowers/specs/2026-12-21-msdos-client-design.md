# FujiBlogger for MS-DOS — design

Date: 2026-12-21. Status: draft for approval (builder check done, owner's answers folded in).

## Intent

Add an MS-DOS client for FujiBlogger, next to the Apple IIc client and the TRS-80 Model 4/4P
client. It should do everything the Model 4 client does: list, read, write, edit, publish
and delete posts, plus stats, a network test and configuration. The interface draws its
borders, dividers and lines with CP437 box-drawing characters.

The owner will test on two machines:

| Machine | CPU | Video | Role |
|---|---|---|---|
| AT&T 6300 | 8086, 8 MHz | monochrome monitor | the low-end base target |
| IBM PS/2 Model 30 286 | 286 | colour VGA | the "better machine" |

The menus and post handling move into a **shared core** used by both the Model 4 and DOS
clients. That way, later fixes and features reach both machines at once (owner's choice,
option 1 below).

## Goals

- Feature parity with the Model 4 client (`client/src/model4/README.md`, the menu table):
  1. List Posts: up to 20, with a published marker. From the list: read, edit, publish/unpublish, delete.
  2. New Post: title, category, then the full-screen editor.
  3. Edit Post, 4. Toggle Publish, 5. Delete Post.
  6. Stats: post count, category count, average size, posts per month, posts per category as bars.
  7. Network Status: ping the server and check the API key.
  8. Configuration: server URL and API key, kept in the same FujiNet appkeys as the other
     clients (creator `BEE5h`, app 1, key 0 the URL, key 1 the API key).
- CP437 box drawing for the screen frame, rules, the list and bars (for example `╔═╗║╚╝`,
  `─`, `│`, `├┤`, and `█▓▒░` for the stats bars).
- **Hard requirement:** runs on MS-DOS 3.3 and later, on an 8086, in 640 KB.
- **Ideal:** runs in 256 KB or less (including DOS and the FujiNet driver).
- **Nice to have:** runs on MS-DOS 2.11 (for a PCjr). Avoid DOS 3+-only calls where it costs nothing.
- Base features work on the weakest machine. Better machines may get extras on top
  (colour, a larger post size), never in place of the base.

## Non-goals

- No QR-code key handoff (an Apple II-only feature). Configuration works as on the Model 4:
  the key is typed in.
- No mouse, no graphics modes, no Windows or protected-mode build.
- No FujiNet-firmware (fujinet-lib / `FUJINET.SYS` firmware build) DOS backend in the first version. The owner wants
  both kinds eventually, as the Model 4 has; fujinet-nio comes first. `net.h` keeps the door open, and the
  build should be laid out so a `FUJINET=fujinet` DOS variant can be added later (as on the Model 4).

## Anti-goals (failure even if it "works")

- The Model 4 client stops working or changes how it behaves because of the refactor.
- The Apple II build breaks, or starts compiling code that isn't its own.
- The UI is unusable on the 6300's monochrome screen: invisible highlights, or colour-only cues.
- Noticeably slow screen drawing or typing lag in the editor on the 8 MHz 8086.

## Constraints and findings

- **Toolchain:** Open Watcom (`/opt/watcom`). MekkoGX already has an `msdos` platform
  (`client/mekkogx/platforms/msdos.mk`, `toolchains/ow2.mk`: `wcc -0 -bt=dos`, `wlink SYSTEM
  dos`, a 360 KB FAT floppy image built with `mformat`/`mcopy`).
- **FujiNet on DOS: fujinet-nio first (owner's decision).** fujinet-nio-lib (pinned in
  `_cache/model4/fujinet-nio-lib`, see its `docs/transport-backends.md` and
  `src/platform/msdos/`) has three MS-DOS backends:
  - `msdos-serial`: the program drives the COM1/COM2 UART itself (8250-compatible, default
    115200 baud). No resident driver, which is best for the 256 KB goal.
  - `msdos-f5` and `msdos-ioctl`: go through the NIO build of `FUJINET.SYS`, which owns the
    COM port. Needed when the machine also uses FujiNet-provided DOS drives.
  The FujiNet-firmware path (fujinet-lib v4.10.0's `msdos/` target over `INT F5h`) is a later
  variant, not in v1.
- nio-config also has a `src/platform/msdos/`. The builder should look at what it offers
  (console, widgets) before writing the DOS platform layer from scratch, but the CP437 look in
  this design takes priority over reusing it as-is.
- **The Apple II build compiles everything in `client/src/*.c`** (`SRC_DIRS = src
  src/%PLATFORM%`). The shared core and the DOS code must therefore live in subdirectories,
  and the DOS build must not pick up `src/*.c`.
- **What the Model 4 client depends on today** (the portability surface):
  - console: `con_clear`, `con_put`, `con_fill`, `con_cursor`, `con_getkey`, `CON_COLS`, from nio-config
  - widgets: `list_*` (draw, draw_row, draw_all, key_draw) and `field_edit`, from nio-config's
    `ui_widgets.h`
  - frame: `ui_frame`, `ui_footer`, `ui_status`, `ui_status_wait`, `ui_text`, `ui_put_clip`,
    `ui_dec` (`src/model4/ui.c`, written for LS-DOS)
  - keys: `KEY_BREAK/ENTER/UP/DOWN/LEFT/RIGHT/SUP/SDOWN/SLEFT/SRIGHT/F1/F3`, and the editor's
    own `K_BS` (SHIFT+CLEAR) and `K_DEL` (CTL+D)
  - editor: one inline-asm `@KBD` poll (`kbd_raw`) for "is a key waiting"
  - `doc.c`: `doc_text()` maps non-ASCII to `?` because 80h–BFh are block graphics on the 4
  - layout constants assume an 80×24 screen (content rows 3–20, status row 22, footer row 23)
  - `net.h`, `settings.c`, `doc.c` and the app logic in `fb4p.c` have no TRS-80 hardware calls
- **Memory:** in the Watcom small model, the program's static data (8 KB document, 800-entry
  line table, the list arrays, URL/JSON buffers) is well under 64 KB. Code is about the same
  size as the Model 4's. The base build should sit far below 256 KB.

## Approaches (the owner chose 1)

1. **Shared core plus per-machine platform layers (chosen).** Move the app logic (`fb4p.c`),
   the document (`doc.c`), the editor logic (`editor.c`), settings and `net.h` into a shared
   directory, and give each machine a small layer: console, keys, frame and widgets.
   - Pros: one place to fix bugs and add features.
   - Cons: reworks a client already verified on a real 4P, so the Model 4 has to be re-checked
     (MAME smoke test, then real hardware).
2. **Copy the Model 4 client into `src/msdos/` and adapt it.**
   - Pros: fastest, and the Model 4 is untouched.
   - Cons: two copies of about 2,200 lines that drift apart.
3. **Port the Apple II `main.c`.** Rejected: it's tied to cc65 and the Apple memory map, and
   it's larger and less modular than the Model 4 client.

## The design

### Layout of the code

```
client/src/
  *.c                 Apple II (unchanged)
  shared/             machine-independent: app.c (from fb4p.c), doc.c/h, editor.c/h,
                      settings.c/h, net.h, ui.h (the interface every platform provides),
                      keys.h (logical key names)
  model4/             TRS-80: crt0, its ui.c (frame over nio-config), keys mapping, kbd poll,
                      nio/net.c, fujinet/net.c, portio.c
  msdos/              DOS: video.c (direct VRAM console), ui.c (CP437 frame), widgets.c
                      (list, field_edit), keys mapping, net glue (fujinet-nio-lib MS-DOS
                      transport), main start-up
```

The exact file split is the builder's call. The rule is that `shared/` contains no machine
code, no inline asm and no machine-specific key codes.

### The platform interface (my call: the builder may refine it)

The shared code sees **logical keys**, not raw codes. Each platform maps its keys onto them:

| Logical | Model 4 | DOS |
|---|---|---|
| `K_BACK` (back/cancel) | BREAK | Esc |
| `K_OK` | ENTER | Enter |
| `K_UP` / `K_DOWN` / `K_LEFT` / `K_RIGHT` | arrows | arrows |
| `K_PGUP` / `K_PGDN` | SHIFT+Up/Down | PgUp / PgDn |
| `K_HOME` / `K_END` (start/end of line) | SHIFT+Left/Right | Home / End |
| `K_BS` | SHIFT+CLEAR | Backspace |
| `K_DEL` | CTL+D | Del |
| `K_SAVE` | F1 | F2 (and Ctrl+S) |
| `K_HELP` | F3 | F1 |
| `K_CLEARFIELD` (in a text field) | SHIFT+Left | Ctrl+Y (my call) |

DOS keeps the usual convention that F1 is help. Key help lines and the editor's help screen
come from strings each platform supplies, so the 4P still says "BREAK" and DOS says "Esc".

Other parts of the interface:

- a non-blocking `kbd_poll()`, used by the editor's "handle waiting keys before redrawing"
  loop. DOS implements it with BIOS `INT 16h` AH=01h/00h.
- screen size: `SCR_ROWS` / `SCR_COLS` and the layout rows (content top, rows, status, footer)
  as platform constants. The shared code computes from them. Model 4: 80×24, unchanged values.
  DOS: 80×25.
- `doc_text()`'s character mapping becomes a platform hook or table. The Model 4 keeps
  non-ASCII → `?`. DOS maps printable Latin-1/UTF-8 to CP437 where an equivalent exists, and
  `?` otherwise (the builder's call on how far to go; the base requirement is "never print
  control or garbage glyphs").
- frame and widget functions: same signatures as today's `ui.h` / `ui_widgets.h`. DOS draws
  them with CP437 and attributes; the Model 4 keeps its current look.

### The DOS screen

- **Direct writes to video memory.** Ask the BIOS for the current mode (`INT 10h` AH=0Fh).
  Mode 7 → segment `B000h`; anything else → `B800h`. If the mode isn't an 80-column text
  mode, set mode 3 (or 7 on MDA) at start-up and restore the original mode on exit.
- **Mono vs colour scheme.** Use the monochrome scheme in mode 7 and in mode 2 (BW80). Use the
  colour scheme in mode 3. A `/M` command-line switch forces mono and `/C` forces colour
  (my call). The 6300 often runs a monochrome monitor on its colour-capable adapter, so
  detection can be wrong.
- **Monochrome scheme:** normal, bright (intensity) and reverse video only. Selection is
  reverse video; titles and borders are bright. No cue relies on colour.
- **Colour scheme** (the better-machine extra): a blue-background frame in the classic DOS
  style, a highlighted selection bar, a coloured status line. The builder chooses the palette.
  It must stay readable when VGA greyscale-sums it.
- **CGA snow:** a real IBM CGA shows snow on direct writes. Neither test machine has one. Use
  a `/S` switch for retrace-synchronised writes, off by default (my call; it's cheap to add).
- **Screen layout, 80×25:**

```
╔══════════════════════════════════════════════════════════════════════════════╗
║ FUJIBLOGGER  Posts                                          http://host:8000 ║
╟──────────────────────────────────────────────────────────────────────────────╢
║  * My First Post                                                             ║
║    Draft about the 6300                                                      ║
║    ...                                                       (content rows)  ║
╟──────────────────────────────────────────────────────────────────────────────╢
║ Post saved.                                                    (status row)  ║
╚══ Enter Read  E Edit  P Publish  D Delete  Esc Back ═════════════════════════╝
```

  The key help sits in the bottom border, which gives 20 content rows. The builder may adjust
  the exact rows. The text area and viewer stay **78 columns wide** (`DOC_WIDTH`), so the
  word-wrapping is identical on both machines.

- The hardware cursor is shown only in text fields and the editor (`INT 10h` AH=01h/02h), and
  hidden elsewhere.

### Network and settings

- `net.h` over fujinet-nio's NetworkDevice, mirroring `model4/nio/net.c` (requests written as
  NetworkDevice calls, JSON fields via TranslateConfigure + Read, HTTP status from Info, bodies
  in 512-byte packets, appkeys via fujinet-nio-lib's legacy appkey calls in
  `persist:///FujiNet/*.key`). On DOS the calls go through fujinet-nio-lib's MS-DOS transport
  instead of nioclient at D000h. Where the protocol code in `model4/nio/net.c` is not
  Z80-specific it should move to `shared/` and be used by both.
- **Transport choice (my call; planning found the backends clash, so two EXEs it is):** one EXE that picks at start-up: if the NIO `FUJINET.SYS`
  is loaded (its `INT F5h` vector is set and answers), use `msdos-f5`; otherwise drive COM1
  directly with `msdos-serial` (`/COM2` switch; the speed is a build option, `BAUD=`, since
  fujinet-nio-lib fixes the divisor at compile time). If the
  backends can't be linked into one program (clashing symbols), build two EXEs instead,
  `FUJIBLOG.EXE` (serial) and `FUJIBLF5.EXE` (driver), and say so in the README.
- If no FujiNet answers, say so and still let the user reach Configuration and Quit without
  hanging (a time-out on the serial path).
- Server protocol: unchanged and identical to the Model 4 (480-character body slices, 512-byte
  `/append` chunks with seq, `?key=`, `BlogPostSummary` replies). No server changes.

### Memory

- **Base:** small memory model, `DOC_MAX` 8 KB as on the Model 4. The EXE should be well
  under 64 KB, and DOS + `FUJINET.SYS` + FujiBlogger under 256 KB in total.
- **Extra (later, optional):** on machines with more free memory, a larger post limit using a
  far buffer. This is not in the first version. The shared `doc.c` should keep `DOC_MAX` as a
  per-platform constant so this stays possible.
- The program must refuse cleanly ("not enough memory") rather than crash if DOS can't give it
  what it needs.

### Build

- `make msdos` from `client/` builds `r2r/msdos/FUJIBLOG.EXE` and two floppy images: 360 KB
  5.25" for the 6300 and 720 KB 3.5" for the PS/2 Model 30 (my call). The images hold only the
  program (and a short README); no `FUJINET.SYS`, since the direct-serial path doesn't need it.
- Using MekkoGX's `msdos` platform is preferred, with `SRC_DIRS` set for msdos to
  `src/shared src/msdos`. If MekkoGX can't be made to exclude `src/*.c` cleanly, use a
  `support/msdos/build.sh` like the Model 4's (the builder's call).
- fujinet-nio-lib (and nio-config if used): fetched at pinned commits as
  `support/model4/build.sh` does, with `NIO_LIB=<dir>` etc. to use local checkouts.
- The Model 4 build (`support/model4/build.sh`) is updated to compile `src/shared/` plus
  `src/model4/`.

### Verification

- **Model 4 regression:** `make model4-smoke` (MAME) must pass for both `FUJINET=nio` and
  `FUJINET=fujinet` after the refactor, before any DOS code lands. That is the gate (owner's
  decision): the DOS work does not wait for a real-4P re-check, which the owner does in
  parallel.
- **Apple II:** `make apple2` still builds, and its binary is unchanged by the refactor.
- **DOS, emulated:** the builder's call. The aim is a smoke run in an emulator (DOSBox-X or
  86Box with a serial port bridged to fujinet-nio's POSIX build, as the Model 4 smoke test
  uses)
  against a local server, mirroring `mame_smoke.py`. If bridging the FujiNet proves
  impractical, at least run the UI against a stub `net.c` in an emulator, at 8086 speed, in
  both mono and colour modes.
- **DOS, real:** the owner tests on the 6300 (mono, 8086) and the PS/2 Model 30 (VGA, 286).
- Measure free memory under DOS (`MEM`, or the EXE's load size plus the driver) and record
  whether the 256 KB ideal is met.

## Left to the builder

- Exact file split and names within `shared/`, `model4/` and `msdos/`.
- The colour palette, and the exact screen rows of the DOS layout.
- How far the UTF-8 → CP437 mapping goes.
- The emulator setup for the DOS smoke test.
- MekkoGX vs a standalone build script for DOS.
