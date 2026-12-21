# FujiBlogger MS-DOS Client Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** An MS-DOS FujiBlogger client (fujinet-nio first) with a CP437 interface. It shares its
menus, document and editor code with the TRS-80 Model 4 client.

**Architecture:** The machine-independent code in `client/src/model4/` moves to `client/src/shared/`.
That code is the app logic (`fb4p.c` → `app.c`), `doc.c`, `editor.c`, `settings.c`, `net.h` and the
fujinet-nio NetworkDevice protocol. It reaches the machine through one header, `platform.h`, which
each machine supplies: logical keys, screen layout, key-name strings, a key poll, a glyph mapping,
the `con_*` console and the list/field widgets. `src/model4/` keeps its look. `src/msdos/` adds a
direct-VRAM CP437 console and links fujinet-nio-lib's MS-DOS transports.

**Tech Stack:** C89. z88dk (Model 4). Open Watcom 2 at `/opt/watcom`: `wcc -0 -ms -bt=dos`,
`wlink system dos`. fujinet-nio-lib targets `msdos-serial` and `msdos-f5`. mtools for disk images.
gcc for host unit tests. MAME (Model 4 smoke). QEMU via `~/dev/fujinet-nio-workspace/repos/fujinet-qemu-msdos`
(DOS smoke).

**Spec:** `docs/superpowers/specs/2026-12-21-msdos-client-design.md`

## Global Constraints

- Runs on MS-DOS 3.3+ on an 8086 in 640 KB (hard). DOS + program (+ `FUJINET.SYS` for the F5 build)
  in ≤ 256 KB is the ideal. Don't use DOS calls newer than 2.x where avoidable.
- The base features work on the weakest machine (8 MHz 8086, monochrome). Colour is an extra, never
  the only cue.
- `src/shared/` contains no inline asm, no machine headers and no raw key codes. It must compile
  under sccz80 (z88dk) and Watcom, and with gcc for host tests.
- Model 4 behaviour is unchanged. `make model4-smoke` must pass for `FUJINET=nio` and
  `FUJINET=fujinet` after each task that touches shared or Model 4 code. That is the gate for
  starting DOS work.
- The Apple II build is untouched: nothing new goes in `client/src/*.c`, and `make apple2` still
  builds.
- `DOC_WIDTH` stays 78 on both machines (identical wrapping). `DOC_MAX` is 8192 on both.
- Server protocol unchanged: 480-character body slices, 512-byte `/append` chunks with seq, `?key=`.
- Settings stay in appkeys creator `0xBEE5`, app 1, key 0 the URL, key 1 the API key.
- DOS output: `r2r/msdos/FUJIBLOG.EXE` (direct COM port), `r2r/msdos/FUJIBLF5.EXE` (via NIO
  `FUJINET.SYS`), `r2r/msdos/fujiblog-360k.img`, `r2r/msdos/fujiblog-720k.img`. The images hold the
  EXEs and `README.TXT`, no `FUJINET.SYS`.
- DOS switches: `/M` force mono, `/C` force colour, `/S` snow-safe writes, `/COM2` use COM2 (serial
  EXE only). Serial speed is fixed at build time (`BAUD=`, default 19200, 8N1); there is no `/B`
  switch, because fujinet-nio-lib has no runtime baud setter.
- DOS keys: Esc back, Enter OK, arrows, PgUp/PgDn page, Home/End line start/end, Backspace, Del,
  F2 or Ctrl+S save, F1 help, Ctrl+Y clears a text field. The Model 4 keys are unchanged.
- Commit messages end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. **Ctrl+C / Ctrl+Break during a request or at a menu.** It is ignored: the program does not drop
   to DOS with the screen in a strange mode or the UART half-programmed. Test: Task 6.
2. **No FujiNet answering** (wrong COM port, nothing plugged in, `FUJIBLF5.EXE` without the
   driver). A message appears within about 10 s. Configuration and Quit still work and nothing
   hangs. Test: Task 6 (F5 detection) and Task 7 (smoke step with fujinet-nio stopped).
3. **Non-ASCII post text** (UTF-8 `é`, `—`, `“ ”`; tabs; control bytes). Text shows as a CP437 glyph
   or `?`, control bytes show as spaces, and the wrap columns match the 4P. A byte ≥ 0x80 typed in the
   editor or a text field (Alt+numpad) is **ignored**, not inserted, because the server expects
   UTF-8. Test: Task 4 (`test_glyph`, `test_keys`).
4. **Exit restores the screen.** Quitting puts back the original video mode and cursor shape, even
   when started from mode 7, from 40 columns, or on an error path. Test: Task 6 (smoke checks
   mode after quit).
5. **Running in 256 KB.** The program fits with DOS 3.3 in 256 KB (serial EXE; measure the F5 EXE
   too). Test: Task 7 (the EXE's memory requirement computed from its header and recorded).

---

### Task 1: Host test harness and doc.c characterization tests

**Files:**
- Create: `client/tests/host/Makefile`, `client/tests/host/test_doc.c`, `client/tests/host/tap.h`
- Test: same

**Interfaces:**
- Consumes: `src/model4/doc.h` (`doc`, `doc_len`, `doc_line`, `doc_lines`, `doc_wrap_all`,
  `doc_line_of`, `doc_edit`, `doc_changed_end`, `doc_text`) as it is today.
- Produces: `make -C client/tests/host` builds and runs every `test_*.c` with gcc
  (`-std=c89 -Wall -Werror`) and exits non-zero on failure. Its include path is a variable
  (`INC ?= -I../../src/model4`) that Task 2 changes to `-I../../src/shared -Ifake`.
  `tap.h` has `CHECK(cond)`, `CHECK_STR(a,b)` and `CHECK_INT(a,b)`, and a summary at the end of `main`.

- [ ] **Step 1: Write the characterization tests in `test_doc.c`**
  These pin the current wrapping so the refactor can't drift:
  - `"hello\n"` → `doc_lines == 2`, line 1 empty.
  - 100 `'a'`s with no spaces → line 0 is 78 chars, line 1 is 22.
  - Words wrap at the last space within 78 columns: a line `"x "`×40 breaks so line 0's text
    length (from `doc_text`) is ≤ 78 and ends at a word boundary.
  - `doc_text` on `"a\tb\x01c"` gives `"a b c"` (control → space).
  - `doc_text` on `"caf\xC3\xA9!"` gives `"caf?!"`: the continuation byte takes no column.
  - `doc_text` skips `\r` in `"ab\r\n"`.
  - `doc_edit`: insert `"zz"` at 5 in a 3-line doc. The return value ≤ the line containing 5, and
    `doc_line` equals a fresh `doc_wrap_all()` of the same text (compare arrays).
  - `doc_line_of(doc_len)` is the last line.

- [ ] **Step 2: Run the tests: they must pass against the current `doc.c`**
  Run: `make -C client/tests/host`
  Expected: all checks pass. These are characterization tests: a failure means the test is wrong,
  not the code.

- [ ] **Step 3: Commit**
  `git add client/tests/host && git commit -m "Host tests: pin doc.c wrapping before the shared-core move"`

### Task 2: Move the machine-independent code to `src/shared/` behind `platform.h`

**Files:**
- Create: `client/src/shared/` holding `app.c` (from `model4/fb4p.c`), `doc.c`, `doc.h`, `editor.c`,
  `editor.h`, `settings.c`, `settings.h`, `net.h` and `ui.h` (moved with `git mv`).
- Create: `client/src/model4/platform.h`, `client/src/model4/plat.c`, `client/tests/host/fake/platform.h`
- Modify: `client/src/model4/ui.c` (keeps `ui_frame/footer/status/status_wait/text/put_clip`;
  `ui_dec` moves to `shared/ui_common.c`), `client/support/model4/build.sh`, `client/src/model4/README.md`
  (paths), `client/tests/host/Makefile` (include path)

**Interfaces:**
- Produces `platform.h`, which every platform supplies. `shared/ui.h` includes it first:
  - Screen: `SCR_COLS`, `SCR_ROWS`, `UI_TOP` (first content row), `UI_ROWS` (content rows),
    `UI_STATUS`, `UI_FOOT`. Model 4: 80, 24, 3, 18, 22, 23.
  - Logical keys: `K_BACK K_OK K_UP K_DOWN K_LEFT K_RIGHT K_PGUP K_PGDN K_HOME K_END K_BS K_DEL
    K_SAVE K_HELP`. Model 4 values: `KEY_BREAK KEY_ENTER KEY_UP KEY_DOWN KEY_LEFT KEY_RIGHT KEY_SUP
    KEY_SDOWN KEY_SLEFT KEY_SRIGHT 0x1F 0x04 KEY_F1 KEY_F3`.
  - Key names, for building footer strings by literal concatenation: `KN_BACK` ("BREAK"),
    `KN_OK` ("ENTER"), `KN_SAVE` ("F1"), `KN_HELP` ("F3"), `KN_PAGE` ("SHIFT+Up/Down").
  - `int kbd_poll(void);`: a waiting key in `con_getkey()`'s codes, or -1. Model 4: today's
    `kbd_raw` asm, moved to `plat.c`.
  - `char plat_glyph(const uint8_t *p, const uint8_t *end);`: the display char for a byte ≥ 0x80 at
    `p` (a UTF-8 lead or a stray byte). Model 4 always returns `'?'`.
  - `extern const char *const ui_editor_help[];`: the editor's help-screen lines, NULL-terminated.
    Model 4: the current F3 text, moved verbatim.
  - The `con_*` console and the `list_t`/`list_*`/`field_edit` widgets, with nio-config's
    `ui_widgets.h` signatures (Model 4: includes nio-config's headers).
- `doc_text` calls `plat_glyph` where it now writes `'?'` for `c >= 0x80`.
- Every literal row number, `18`/`VIEW_ROWS` and `TOP`/`ROWS` in `app.c` and `editor.c` becomes a
  `UI_*` expression. Every `KEY_*` in them becomes a `K_*`, and every footer or help string that
  names a key uses `KN_*`.

- [ ] **Step 1: Point the host tests at the new layout and add the fake platform**
  `fake/platform.h` defines the Model 4 layout constants, `plat_glyph` returning `'?'`, and nothing
  else that `doc.c` needs. Set `INC = -I../../src/shared -Ifake`.
  Run: `make -C client/tests/host`
  Expected: FAIL, `doc.h` not found.

- [ ] **Step 2: `git mv` the files and add `model4/platform.h` and `model4/plat.c` as above**
  `build.sh` compiles `src/shared/*.c src/model4/*.c` with `-Isrc/shared -Isrc/model4` in front of
  the existing includes, for both `FUJINET` values.

- [ ] **Step 3: Host tests pass**
  Run: `make -C client/tests/host`
  Expected: all pass, unchanged from Task 1.

- [ ] **Step 4: Both Model 4 builds build and pass the MAME smoke test**
  Run: `cd client && make model4-smoke && make model4-smoke FUJINET=fujinet`
  Expected: both exit 0.
  Also run `grep -nE '__naked|#asm|KEY_[A-Z]|0x1F|0x04' src/shared/*.c`.
  Expected: no output.

- [ ] **Step 5: The Apple II build is unaffected**
  Run: `cd client && make apple2`
  Expected: builds, with no `src/shared` or `src/model4` objects in `build/apple2`.

- [ ] **Step 6: Commit**
  `git commit -m "Model 4 client: move menus, document and editor to src/shared behind platform.h"`

### Task 3: The fujinet-nio NetworkDevice protocol as shared code over `fn_raw_call`

**Files:**
- Create: `client/src/shared/nio_net.c` (`net_open/write/result/json/read/close`, appkey wrappers,
  from `model4/nio/net.c`), `client/tests/host/test_nio_net.c`, `client/tests/host/fake/fn_raw_fake.c`
- Modify: `client/src/model4/nio/net.c` (keeps only `net_init`, the UART setup and the
  `fn_raw_call` built on `nioRequestRaw`), `client/support/model4/build.sh`

**Interfaces:**
- Consumes: `fn_raw_call(device, command, request, request_length, reply, reply_capacity, *response)`
  from fujinet-nio-lib's `fn_raw.h`, returning `FN_OK` or `FN_ERR_TIMEOUT`/`FN_ERR_TRANSPORT`/...,
  with `response->status` (NIO status) and `response->payload_length`.
- Produces: `net.h`'s full contract for every fujinet-nio build. `nio_net.c` keeps a static reply
  buffer of `CHUNK + 16` bytes (CHUNK 512). Retries `ST_NOTREADY`/`ST_BUSY` up to `PATIENCE` 5000.
  A transport error → `NET_NOFUJINET`. Info flag `0x04` unset → `NET_NOREPLY`. HTTP 2xx → `NET_OK`,
  401/403 → `NET_BADKEY`, 404 → `NET_NOTFOUND`, else `NET_FAILED`.

- [ ] **Step 1: Write `test_nio_net.c` against a scripted fake `fn_raw_call`**
  The fake records each request (device, command, bytes) and replays queued replies.
  - `test_open_bytes`: `net_open(NET_PUT, "http://h/x", 300)` sends device `0xFD`, command `0x01`,
    payload `01 03 0A 0A 00 'http://h/x' 00 00 2C 01 00 00 00 00`. A reply whose bytes 4–5 are
    `34 12` makes the next `net_close` send handle `0x1234`.
  - `test_write_chunks`: `net_write` of 1100 bytes sends three Write requests, at offsets 0, 512
    and 1024, of 512, 512 and 76 bytes.
  - `test_result_mapping`: Info replies with flags `0x04` and HTTP 200/201/401/403/404/500 →
    `NET_OK, NET_OK, NET_BADKEY, NET_BADKEY, NET_NOTFOUND, NET_FAILED`. Flags `0x00` → `NET_NOREPLY`.
  - `test_transport_error`: the fake returns `FN_ERR_TIMEOUT` on Open → `NET_NOFUJINET`.
  - `test_busy_retry`: two `ST_BUSY` replies, then Ok → `NET_OK` after 3 calls.
  - `test_json`: `net_json("/0/title", buf, 256)` sends Translate `01 00 <len> "/0/title"`, then a
    Read. The reply data `"Hi"` with eof → `buf == "Hi"`, return 2.

- [ ] **Step 2: Run: fails to link (no `nio_net.c`)**
  Run: `make -C client/tests/host`
  Expected: FAIL, undefined `net_open`.

- [ ] **Step 3: Split `model4/nio/net.c` into `shared/nio_net.c` (protocol over `fn_raw_call`) and the Model 4 remainder**

- [ ] **Step 4: Host tests pass**
  Run: `make -C client/tests/host`
  Expected: PASS.

- [ ] **Step 5: Model 4 nio smoke still passes**
  Run: `cd client && make model4-smoke && make model4-smoke FUJINET=fujinet`
  Expected: both exit 0. This is the gate to start Tasks 4–7.

- [ ] **Step 6: Commit**
  `git commit -m "Share the fujinet-nio NetworkDevice protocol (shared/nio_net.c over fn_raw_call)"`

### Task 4: DOS platform: keys, glyphs, video detection, console

**Files:**
- Create: `client/src/msdos/platform.h`, `msdos/keys.c` (+ `keys.h`), `msdos/glyph.c`,
  `msdos/vmode.c` (+ `vmode.h`), `msdos/video.c` (+ `console.h`)
- Test: `client/tests/host/test_keys.c`, `test_glyph.c`, `test_vmode.c`

**Interfaces:**
- `platform.h` (DOS): `SCR_COLS 80`, `SCR_ROWS 25`, `UI_TOP 3`, `UI_ROWS 19`, `UI_STATUS 23`,
  `UI_FOOT 24`. Key names `"Esc" "Enter" "F2" "F1" "PgUp/PgDn"`. `K_*` are values ≥ 0x100 for
  extended keys. `K_OK` 0x0D, `K_BACK` 0x1B, `K_BS` 0x08.
- `int key_translate(uint16_t bios_ax);` (pure, `keys.c`): `INT 16h` AX → `K_*`, or a printable
  ASCII 0x20–0x7E, or -1 for keys to drop. Scan codes: Up 48h, Down 50h, Left 4Bh, Right 4Dh,
  PgUp 49h, PgDn 51h, Home 47h, End 4Fh, Del 53h, F1 3Bh, F2 3Ch. Ctrl+S (AL 13h) → `K_SAVE`.
  Ctrl+Y (AL 19h) → `K_CLEARFIELD`. AL ≥ 0x80 with a zero scan code (Alt+numpad) → -1. Grey
  keys (AL E0h) are treated like the scan code.
- `char plat_glyph(const uint8_t *p, const uint8_t *end);` (pure, `glyph.c`): decodes a 2-byte
  UTF-8 sequence (lead C2–DF) and maps U+00A0–U+00FF to CP437 where CP437 has the letter (é→82h,
  ü→81h, ñ→A4h, £→9Ch, °→F8h, ½→ABh, «»→AEh/AFh, ¿→A8h, ¡→ADh, ß→E1h, and the other accented
  vowels CP437 has). U+2014/2013 (lead E2) → `'-'`. U+201C/201D → `'"'`. U+2018/2019 → `'\''`.
  U+2026 → `'.'`. Anything else, or a truncated sequence, → `'?'`.
- `typedef struct { uint16_t seg; uint8_t mono; uint8_t set_mode; } vmode_t;`
  `vmode_t vmode_pick(uint8_t bios_mode, uint8_t force);` (pure, `vmode.c`), where `force` is 0,
  `'M'` or `'C'`. Mode 7 → `B000`, mono, no change. Mode 2 → `B800`, mono. Mode 3 → `B800`,
  colour. Modes 0/1/4–6 and others → set mode 3 (`set_mode = 3`), colour unless forced. `force`
  overrides `mono` only, never the segment.
- `video.c`: `con_clear`, `con_put`, `con_fill`, `con_cursor`, `con_getkey` (blocking `INT 16h`
  AH=0 through `key_translate`, looping on -1), `kbd_poll` (AH=1 then AH=0), and
  `void con_attr(uint8_t role)`, with roles `A_NORMAL A_BRIGHT A_REVERSE A_BORDER A_TITLE A_STATUS`.
  Also `void video_init(uint8_t force, uint8_t snow)` and `void video_done(void)`, which restore
  the mode and cursor shape. Writes go through a `far` pointer to `seg:0`. With `snow`, wait for
  retrace (port 3DAh bit 0) before each write run. The cursor is shown only via
  `con_cursor`/`con_cursor_off()`.
- The mono attribute table uses only 07h, 0Fh, 70h and 01h-free values. The colour table is the
  builder's choice, with the selection bar's contrast surviving greyscale.

- [ ] **Step 1: Write `test_keys.c`, `test_glyph.c` and `test_vmode.c` with the values above**
  Include in `test_keys`: `key_translate(0x0000 | 0xE9)` (Alt+233) → -1, and `0x011B` → `K_BACK`.
  Include in `test_glyph`: `"\xC3\xA9"` → `'\x82'`, `"\xE2\x80\x94"` → `'-'`, a lone `"\xC3"` at
  `end` → `'?'`, `"\xF0\x9F\x98\x80"` → `'?'`.

- [ ] **Step 2: Run: fail (undefined)**
  Run: `make -C client/tests/host`
  Expected: FAIL.

- [ ] **Step 3: Implement `keys.c`, `glyph.c`, `vmode.c`, `video.c` and `platform.h`**
  The Makefile compiles the pure files with gcc. `video.c` is DOS-only.

- [ ] **Step 4: Host tests pass, and every msdos file compiles with Watcom**
  Run: `make -C client/tests/host && for f in client/src/msdos/*.c; do WATCOM=/opt/watcom INCLUDE=/opt/watcom/h /opt/watcom/binl64/wcc -0 -ms -bt=dos -zq -Iclient/src/shared -Iclient/src/msdos -fo=/tmp/x.obj $f || exit 1; done`
  Expected: PASS, no Watcom errors.

- [ ] **Step 5: Commit**
  `git commit -m "MS-DOS platform: keys, CP437 glyphs, video mode and direct-VRAM console"`

### Task 5: DOS CP437 frame and widgets

**Files:**
- Create: `client/src/msdos/ui.c` (frame, footer, status, `ui_text`, `ui_put_clip`, `ui_editor_help`),
  `client/src/msdos/widgets.c` (+ `ui_widgets.h`, the same API as nio-config's)
- Test: `client/tests/host/test_list.c`

**Interfaces:**
- Consumes: Task 4's `con_*`, `con_attr`, `K_*`.
- Produces: `ui_frame(title, hint)` draws the full border. Row 0 is `╔═…═╗` (C9 CD BB). Row 1 is
  `║ FUJIBLOGGER  <title> … <hint> ║` (BA). Row 2 is `╟─…─╢` (C7 C4 B6). Rows 3–21 are blank with
  `║` at columns 0 and 79. Row 22 is `╟─…─╢`, and row 23 is the status row inside `║`.
  `ui_footer(text)` writes ` text ` into row 24 `╚═…═╝` (C8 CD BC) starting at column 2, clipped
  to column 77. `ui_text` and `ui_put_clip` never write columns 0 or 79 when given `col` ≥ 1, pass
  bytes ≥ 0x80 through, and turn control bytes into spaces. `list_*`: the selected row is drawn
  in `A_REVERSE` with a `►` (10h) marker at the row's first column, so it's visible on mono even
  without reverse. `list_key` does Up/Down by one and `K_PGUP`/`K_PGDN` by height-1, with the
  `LIST_*` returns of nio-config. `field_edit` adds `K_CLEARFIELD`, ignores bytes ≥ 0x80, and shows
  the hardware cursor at the insert point. Stats bars (in `app.c`) use `█` (DB) for whole cells.

- [ ] **Step 1: Write `test_list.c`**
  `list_key` on count 30, height 19: from sel 0, Down → sel 1 and `LIST_MOVED`. Up at 0 →
  `LIST_EDGE_UP`. `K_PGDN` from 0 → sel 18, then again → sel 29 (clamped). `'x'` → `LIST_NONE`.
  The drawing functions are stubbed out of the host build by a `LIST_LOGIC_ONLY` define.

- [ ] **Step 2: Run: fail**
  Run: `make -C client/tests/host`
  Expected: FAIL.

- [ ] **Step 3: Implement `ui.c` and `widgets.c`; make `app.c` draw stats bars with a platform `UI_BAR_CHAR`**
  The Model 4 `platform.h` defines `UI_BAR_CHAR` as its current bar character, and DOS as `'\xDB'`.

- [ ] **Step 4: Host tests pass; Watcom compiles; Model 4 smoke unaffected**
  Run: `make -C client/tests/host`, the Watcom loop from Task 4, then `cd client && make model4-smoke`
  Expected: all pass.

- [ ] **Step 5: Commit**
  `git commit -m "MS-DOS client: CP437 frame, list and text-field widgets"`

### Task 6: DOS start-up, net glue and build: two EXEs and two disk images

**Files:**
- Create: `client/src/msdos/main.c` (start-up, switches, Ctrl+Break, `net_init`),
  `client/src/msdos/README.TXT`, `client/support/msdos/build.sh`
- Modify: `client/Makefile` (a `msdos` target alongside `model4`), `client/src/shared/app.c`
  (if the entry point needs renaming: `app_run(void)` called from each platform's `main`)

**Interfaces:**
- Consumes: Tasks 3–5. Also fujinet-nio-lib `msdos-serial` and `msdos-f5` archives,
  `fn_msdos_serial_set_com(uint8_t)` and `FN_MSDOS_F5_INT`/`FN_MSDOS_F5_DETECT` from `fn_msdos.h`.
- Produces: `make msdos [BAUD=19200]` → the four outputs in Global Constraints.
  - `build.sh` fetches fujinet-nio-lib at the Model 4's pinned `NIO_LIB_REV` (`NIO_LIB=<dir>`
    overrides). It builds its `msdos-serial` and `msdos-f5` libraries with
    `-DFN_MSDOS_BAUD_DIVISOR=$((115200/BAUD))`, sets `WATCOM`, `INCLUDE` and `PATH` for
    `/opt/watcom/binl64` (`WATCOM=` overrides), and compiles `src/shared/*.c src/msdos/*.c` twice
    (`-DFB_F5` for the driver build) with `wcc -0 -ms -bt=dos -os -zq`. It links with
    `wlink system dos option stack=4096`, then makes both images with `dd` + `mformat -f 360|720` +
    `mcopy`.
- `main.c`: parse `/M /C /S /COM2` case-insensitively; an unknown switch prints usage and exits 1
  before touching the screen. `signal(SIGINT, SIG_IGN)` and `signal(SIGBREAK, SIG_IGN)`. F5 build:
  if the `INT F5h` vector is 0000:0000, or the detect call doesn't answer, print "FUJINET.SYS (NIO)
  is not loaded. Use FUJIBLOG.EXE to talk to the FujiNet directly." and exit 2 before
  `video_init`. Serial build: `fn_msdos_serial_set_com(2)` for `/COM2`. Then `video_init`,
  `app_run()`, `video_done()`. `atexit(video_done)` covers the error paths.

- [ ] **Step 1: Write the build script and the `msdos` Makefile target; run it**
  Run: `cd client && make msdos`
  Expected: the four outputs exist. `mdir -i r2r/msdos/fujiblog-360k.img ::` lists `FUJIBLOG.EXE`,
  `FUJIBLF5.EXE` and `README.TXT`.

- [ ] **Step 2: Size check**
  Run: `ls -l r2r/msdos/*.EXE`, and read each EXE header's image size + minalloc (a 3-line python
  script in `support/msdos/memreq.py`, used again in Task 7).
  Expected: each needs < 64 KB beyond its image, and the total is recorded in the commit message.

- [ ] **Step 3: Commit**
  `git commit -m "MS-DOS client: start-up, fujinet-nio transports and make msdos"`

### Task 7: DOS smoke test in QEMU against POSIX fujinet-nio

**Files:**
- Create: `client/support/msdos/qemu_smoke.py`
- Modify: `client/Makefile` (`msdos-smoke` target)

**Interfaces:**
- Consumes: `~/dev/fujinet-nio-workspace/repos/fujinet-qemu-msdos` (`build-nio-qcow`,
  `run-qemu-nio`, `qemu-nio-monitor`, `BASE_IMAGE`) and the POSIX `fujinet-nio` `fujibus-tcp-debug`
  build. Paths default as in that workspace and are overridden by `NIO_WORKSPACE`, `BASE_IMAGE` and
  `NIO_BIN`, mirroring `support/model4/mame_smoke.py`. The local server and seeding work as
  `mame_smoke.py` does (reuse its helpers by import if they are importable; otherwise copy the
  small server-start function).
- Keys go in through the QEMU monitor's `sendkey`. The screen is read by dumping physical memory at
  `0xB8000` (4000 bytes) through the monitor and decoding the character bytes.

- [ ] **Step 1: Write `qemu_smoke.py` with the same checks as `mame_smoke.py`**
  The checks: configuration, list, read, new + save, edit, publish, delete, stats, network test,
  quit, restart with settings kept. Run them with `FUJIBLF5.EXE` (driver loaded). Add three DOS
  checks:
  - Row 0 col 0 of the list screen is byte `C9` (CP437 frame present).
  - Ctrl+Break at the main menu leaves the menu on screen (Review Focus 1).
  - After quit, the BIOS mode (via the monitor reading `0x449`) equals the mode before start
    (Review Focus 4).
  - With fujinet-nio stopped, Network Status → Test shows a "FujiNet not answering" message within
    15 s, and Esc still returns to the menu (Review Focus 2).
  If the image can boot without `FUJINET.SYS` (a second CONFIG), repeat the list check with
  `FUJIBLOG.EXE`. Otherwise print "serial EXE not exercised" and do not fail.
  Finally, print `memreq.py`'s figure for both EXEs plus DOS and driver against 256 KB (Review
  Focus 5).

- [ ] **Step 2: Run it**
  Run: `cd client && make msdos-smoke`
  Expected: exits 0. Every check passes, and the memory line is printed. Without `BASE_IMAGE`, it
  exits 77 with "skipped: BASE_IMAGE not set" and the reason.

- [ ] **Step 3: Commit**
  `git commit -m "MS-DOS client: QEMU smoke test against POSIX fujinet-nio"`

### Task 8: Documentation

**Files:**
- Create: `client/src/msdos/README.md` (status, keys, switches, building, running, the two EXEs,
  BAUD and 8N1 matching the FujiNet's serial settings, memory figures from Tasks 6–7)
- Modify: `CLAUDE.md` (project structure: `src/shared`, `src/msdos`, `make msdos`), `README.md`
  (platform list), `client/src/model4/README.md` (points to `src/shared` for the common code)

- [ ] **Step 1: Write the docs**
  Every command they show is one that ran in Tasks 6–7.

- [ ] **Step 2: Final full check**
  Run: `make -C client/tests/host && cd client && make apple2 && make model4-smoke && make model4-smoke FUJINET=fujinet && make msdos && make msdos-smoke`
  Expected: all pass (`msdos-smoke` may exit 77 only if `BASE_IMAGE` is unavailable, which must be
  said in the hand-off).

- [ ] **Step 3: Commit**
  `git commit -m "Document the MS-DOS client and the shared core"`
