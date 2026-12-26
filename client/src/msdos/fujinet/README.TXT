FujiBlogger for MS-DOS (FujiNet firmware)
=========================================

Write, edit and publish posts on a FujiBlogger server through a FujiNet.
Needs MS-DOS 3.3 or later, an 8086 or better and 640 KB.

This disk is for a FujiNet that runs fujinet-firmware. A fujinet-nio
needs the other FujiBlogger disk.

FUJIBLOG.EXE talks to the FujiNet through FUJINET.SYS, which comes with
the FujiNet and must be loaded from CONFIG.SYS, with the FujiNet on (it does
not stay loaded when no FujiNet answers):

    DEVICE=FUJINET.SYS

The driver sets the serial port and its speed: COM1 at 115200 baud,
unless its line in CONFIG.SYS says otherwise, for example
DEVICE=FUJINET.SYS FUJI_PORT=2 FUJI_BPS=19200. The speed has to be the
FujiNet's own.

Switches
  /M     Monochrome: no colours, whatever the display.
  /C     Colour, even in mode 2 (80x25 black and white).
  /S     No snow on an IBM CGA (slower drawing).

On a monochrome monitor, use /M. An AT&T 6300 with its monochrome
monitor usually runs the colour video mode, so it gets colours otherwise.

The logo at the start goes away after 3 seconds, or at a key.

Set the server URL and the API key under 5. Configuration. They are kept
on the FujiNet, on its SD card: without a card they are not saved.

Keys: arrows move, Enter chooses, Esc goes back, PgUp/PgDn page,
F1 help, F2 or Ctrl+S saves, Ctrl+Y clears a field.

2. Edit Posts reads and edits. With a post open, E edits its text, T its
title and category, P publishes or unpublishes it, D deletes it. While
editing, F3 publishes or unpublishes and F4 deletes.
