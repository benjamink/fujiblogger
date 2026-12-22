#!/usr/bin/env python3
"""Draw the FujiBlogger logo (fujiblogger-logo.png) in text-mode block graphics.

Usage:
    python3 gen_text.py msdos  output.c   # CP437 half blocks and line characters, 80x25
    python3 gen_text.py model4 output.c   # TRS-80 Model 4 2x3 block graphics, 80x24
    python3 gen_text.py msdos|model4      # preview on the terminal

A character screen is too coarse to scale the image down to, so the logo is redrawn: the
circles and lines from their positions in it, the name in a pixel font.

Output: splash_art[], as src/shared/splash.c reads it: runs of row, column, colour role
(console.h's A_*, 0 on the Model 4), characters, 0; then FFh. The version and "Press any key..."
are printed by splash.c.
"""

import sys

COLS = 80

# In units of the circles' spacing, x and y from the black disc's centre
CIRCLES = [(0, -1), (-1, 0), (1, 0), (1, 1)]
HLINES = [(-1, -1.38, -0.5), (-1, 0.5, 1.36), (0, -2.05, -1.5), (0, 1.5, 1.8),      # y, x from, x to
          (1, -1.24, 0.5), (1, 1.5, 1.8), (2, -0.24, 2.42)]
VLINES = [(0, -1.95, -1.5), (0, 0.5, 2.2), (-1, -1.3, -0.5), (-1, 0.5, 1.53),       # x, y from, y to
          (1, -1.28, -0.5), (1, 1.5, 2.45), (-2, -0.4, 0.4), (2, 1.4, 2.4)]

# 6x10: rows 0-7 above the baseline, 8-9 the descender
FONT = {
    "F": "###### ##.... ##.... #####. ##.... ##.... ##.... ##.... ...... ......",
    "u": "...... ...... ##..## ##..## ##..## ##..## ##..## .##### ...... ......",
    "j": "...##. ...... .####. ...##. ...##. ...##. ...##. ...##. ...##. ####..",
    "i": "..##.. ...... ####.. ..##.. ..##.. ..##.. ..##.. ###### ...... ......",
    "B": "#####. ##..## ##..## #####. ##..## ##..## ##..## #####. ...... ......",
    "l": "####.. ..##.. ..##.. ..##.. ..##.. ..##.. ..##.. ###### ...... ......",
    "o": "...... ...... .####. ##..## ##..## ##..## ##..## .####. ...... ......",
    "g": "...... ...... .##### ##..## ##..## ##..## ##..## .##### ....## .####.",
    "e": "...... ...... .####. ##..## ###### ##.... ##.... .##### ...... ......",
    "r": "...... ...... ##.### ###..# ##.... ##.... ##.... ##.... ...... ......",
}
NAME = "FujiBlogger"


def name_pixels():
    """The set of (x, y) lit in the name, and its width"""
    lit = set()
    for i, ch in enumerate(NAME):
        for y, row in enumerate(FONT[ch].split()):
            lit |= {(i * 7 + x, y) for x, p in enumerate(row) if p == "#"}
    return lit, len(NAME) * 7 - 1


def msdos():
    """{(row, col): (CP437 code, role)}; a circle is 7 columns by 3 rows"""
    BRIGHT, BORDER, TITLE = 1, 3, 4             # console.h
    row0, col0 = 7, COLS // 2                   # the disc's centre
    cells = {}

    # Lines: the arms leaving each cell (1 up, 2 down, 4 left, 8 right), then the character
    arms = {}
    for y, a, b in HLINES:
        r = row0 + y * 3
        for c in range(col0 + round(a * 7), col0 + round(b * 7)):
            arms[r, c] = arms.get((r, c), 0) | 8
            arms[r, c + 1] = arms.get((r, c + 1), 0) | 4
    for x, a, b in VLINES:
        c = col0 + x * 7
        for r in range(row0 + round(a * 3), row0 + round(b * 3)):
            arms[r, c] = arms.get((r, c), 0) | 2
            arms[r + 1, c] = arms.get((r + 1, c), 0) | 1
    for at, a in arms.items():
        cells[at] = (0xC5 if a & 3 and a & 12 else 0xB3 if a & 3 else 0xC4, BORDER)

    def circle(x, y, rows, role):
        for r, line in enumerate(rows):
            for c, ch in enumerate(line):
                at = (row0 + y * 3 - 1 + r, col0 + x * 7 - 3 + c)
                cells[at] = (ch.encode("cp437")[0], role)

    for x, y in CIRCLES:
        circle(x, y, (" ▄▀▀▀▄ ", "█     █", " ▀▄▄▄▀ "), BRIGHT)
    circle(0, 0, (" ▄███▄ ", "███████", " ▀███▀ "), TITLE)

    lit, width = name_pixels()
    for x, y in lit:
        r = y // 2
        both = ((x, r * 2) in lit) | ((x, r * 2 + 1) in lit) << 1
        cells[16 + r, (COLS - width) // 2 + x] = ((0, 0xDF, 0xDC, 0xDB)[both], BRIGHT)
    return cells


def model4():
    """{(row, col): (80h + bits, 0)}; pixels are 1/2 by 1/3 of a cell, a circle 15 by 9 of them"""
    x0, y0 = COLS, 18                           # the disc's centre, in pixels
    lit = set()
    for y, a, b in HLINES:
        lit |= {(x, y0 + y * 9) for x in range(x0 + round(a * 15), x0 + round(b * 15) + 1)}
    for x, a, b in VLINES:
        lit |= {(x0 + x * 15, y) for y in range(y0 + round(a * 9), y0 + round(b * 9) + 1)}

    half = (3, 5, 6, 7, 7, 7, 6, 5, 3)          # half the circle's width in each of its rows
    for cx, cy in CIRCLES + [(0, 0)]:
        for i, h in enumerate(half):
            y = y0 + cy * 9 - 4 + i
            inner = -1 if (cx, cy) == (0, 0) else h - 1
            if 0 < i < 8:                       # reach the next row out, so the outline is closed
                inner = min(inner, min(half[i - 1], half[i + 1]))
            else:
                inner = -1
            for x in range(-h, h + 1):
                lit.discard((x0 + cx * 15 + x, y))
                if abs(x) > inner:
                    lit.add((x0 + cx * 15 + x, y))

    # The name: pixels doubled across, and a few rows of stems repeated for height
    name, width = name_pixels()
    rows = (0, 1, 1, 2, 3, 4, 5, 5, 6, 6, 7, 8, 9)
    for i, y in enumerate(rows):
        for x in range(width):
            if (x, y) in name:
                left = COLS - width + x * 2
                lit |= {(left, 15 * 3 + i), (left + 1, 15 * 3 + i)}

    cells = {}
    for x, y in lit:
        at = (y // 3, x // 2)
        cells[at] = (cells.get(at, (0x80, 0))[0] | 1 << (y % 3 * 2 + x % 2), 0)
    return cells


def runs(cells):
    """(row, col, role, codes): cells side by side in one role, across gaps shorter than a run's header"""
    out = []
    for (r, c), (code, role) in sorted(cells.items()):
        if code == 0x20:
            continue
        if out:
            pr, pc, prole, codes = out[-1]
            gap = c - pc - len(codes)
            if pr == r and prole == role and gap <= 4:
                codes += [0x20] * gap + [code]
                continue
        out.append((r, c, role, [code]))
    return out


def source(target, cells):
    data = []
    for r, c, role, codes in runs(cells):
        data.append([r, c, role] + codes + [0])
    lines = ["/* splash_art.c -- the logo for splash.c. Generated by splash/gen_text.py %s: do not edit. */" % target,
             '#include "splash.h"', "", "const uint8_t splash_art[] = {"]
    for d in data:
        for i in range(0, len(d), 16):
            lines.append("    " + ",".join("0x%02X" % b for b in d[i:i + 16]) + ",")
    lines += ["    0xFF", "};", ""]
    return "\n".join(lines), sum(map(len, data)) + 1


def preview(target, cells):
    for r in range(25 if target == "msdos" else 24):
        row = ""
        for c in range(COLS):
            code = cells.get((r, c), (0x20, 0))[0]
            if target == "msdos":
                row += bytes([code]).decode("cp437")
            else:                               # Braille's dots, for want of 2x3 blocks in every font
                bits = code & 0x3F if code & 0x80 else 0
                row += chr(0x2800 + sum(1 << d for b, d in enumerate((0, 3, 1, 4, 2, 5)) if bits >> b & 1))
        print(row.rstrip())


def main():
    draw = {"msdos": msdos, "model4": model4}
    if len(sys.argv) not in (2, 3) or sys.argv[1] not in draw:
        sys.exit(__doc__)
    target = sys.argv[1]
    cells = draw[target]()
    if len(sys.argv) == 2:
        preview(target, cells)
        return
    text, size = source(target, cells)
    with open(sys.argv[2], "w") as f:
        f.write(text)
    print("Wrote %d bytes of art -> %s" % (size, sys.argv[2]), file=sys.stderr)


if __name__ == "__main__":
    main()
