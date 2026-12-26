FujiBlogger for MS-DOS
======================

Write, edit and publish posts on a FujiBlogger server through a FujiNet.
Needs MS-DOS 3.3 or later, an 8086 or better and 640 KB.

This disk is for a fujinet-nio. A FujiNet that runs fujinet-firmware needs
the other FujiBlogger disk.

FUJIBLOG.EXE   Talks to the FujiNet itself, on COM1 (or COM2 with /COM2).
               Use it when FUJINET.SYS is not loaded (it will not start
               when it is).
FUJIBLF5.EXE   Talks to the FujiNet through FUJINET.SYS (the NIO build),
               which must be loaded from CONFIG.SYS. Use it when FUJINET.SYS
               already has the serial port, e.g. for FujiNet disk drives.

Switches
  /M     Monochrome: no colours, whatever the display.
  /C     Colour, even in mode 2 (80x25 black and white).
  /S     No snow on an IBM CGA (slower drawing).
  /COM2  The FujiNet is on COM2, not COM1 (FUJIBLOG.EXE only).

On a monochrome monitor, use /M. An AT&T 6300 with its monochrome
monitor usually runs the colour video mode, so it gets colours otherwise.

Serial port: FUJIBLOG.EXE runs the port at @BAUD@ baud, 8N1 (8 data bits,
no parity, 1 stop bit). Set the FujiNet's serial port to the same.

The logo at the start goes away after 3 seconds, or at a key.

Set the server URL and the API key under 5. Configuration. They are kept
on the FujiNet.

Keys: arrows move, Enter chooses, Esc goes back, PgUp/PgDn page,
F1 help, F2 or Ctrl+S saves, Ctrl+Y clears a field.

2. Edit Posts reads and edits. With a post open, E edits its text, T its
title and category, P publishes or unpublishes it, D deletes it. While
editing, F3 publishes or unpublishes and F4 deletes.
