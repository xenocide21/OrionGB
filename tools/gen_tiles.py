#!/usr/bin/env python3
"""
Orion GB tile generator.

Edit the ASCII art below, then run:   python3 tools/gen_tiles.py
It rewrites tiles_data.h (the UI tiles + cursor sprite) used by gfx.c.

Pixel legend:  .  = color 0     1 = color 1     2 = color 2     3 = color 3
Which actual colors those are depends on the palette the tile is drawn with
(see gfx.c). By convention: 1 = lines/dim, 2 = accent/ring, 3 = main ink.

IMPORTANT: the ORDER of UI_TILES must match the T_* ids in gfx.h
(first tile here is id 96 = T_HLINE).
"""
import os

UI_TILES = [
    ("HLINE", [
        "........",
        "........",
        "........",
        "11111111",
        "........",
        "........",
        "........",
        "........",
    ]),
    ("VLINE", [
        "...1....",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
    ]),
    ("CORNER_TL", [
        "........",
        "........",
        "........",
        "...11111",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
    ]),
    ("CORNER_TR", [
        "........",
        "........",
        "........",
        "1111....",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
    ]),
    ("CORNER_BL", [
        "...1....",
        "...1....",
        "...1....",
        "...11111",
        "........",
        "........",
        "........",
        "........",
    ]),
    ("CORNER_BR", [
        "...1....",
        "...1....",
        "...1....",
        "1111....",
        "........",
        "........",
        "........",
        "........",
    ]),
    ("TEE_DOWN", [
        "........",
        "........",
        "........",
        "11111111",
        "...1....",
        "...1....",
        "...1....",
        "...1....",
    ]),
    ("TEE_UP", [
        "...1....",
        "...1....",
        "...1....",
        "11111111",
        "........",
        "........",
        "........",
        "........",
    ]),
    ("STAR_S", [
        "........",
        "........",
        "...33...",
        "..3333..",
        "..3333..",
        "...33...",
        "........",
        "........",
    ]),
    ("STAR_M", [
        "........",
        "...33...",
        "...33...",
        ".333333.",
        ".333333.",
        "...33...",
        "...33...",
        "........",
    ]),
    ("STAR_L", [
        "...33...",
        "..3333..",
        ".333333.",
        "33333333",
        "33333333",
        ".333333.",
        "..3333..",
        "...33...",
    ]),
    ("DUST1", [
        "........",
        "........",
        "........",
        "....1...",
        "........",
        "........",
        "........",
        "........",
    ]),
    ("DUST2", [
        "........",
        "........",
        "..2.....",
        "........",
        "........",
        "........",
        ".....2..",
        "........",
    ]),
    ("DOT", [
        "........",
        "..3333..",
        ".333333.",
        ".333333.",
        ".333333.",
        ".333333.",
        "..3333..",
        "........",
    ]),
]

# 9 bar tiles: 0..8 pixels filled (color 3) on a track (color 1)
for k in range(9):
    UI_TILES.append((f"BAR{k}", [
        "........",
        "........",
        "3" * k + "1" * (8 - k),
        "3" * k + "1" * (8 - k),
        "3" * k + "1" * (8 - k),
        "3" * k + "1" * (8 - k),
        "........",
        "........",
    ]))

CURSOR = [
    "33....33",
    "3......3",
    "........",
    "........",
    "........",
    "........",
    "3......3",
    "33....33",
]

SHIP_A = [
    "........", "...3....", "..333...", ".33333..",
    "..333...", ".3.3.3..", "........", "........",
]
SHIP_B = [
    "........", "........", "...3....", "..333...",
    ".33333..", "..333...", "........", "........",
]

# ---- battle sprites (all face right; flip for the left-hand side) ----
FIGHTER = [
    "........", "...1....", ".1.33...", "11333333",
    ".1.33...", "...1....", "........", "........",
]
DESTROYER = [
    "........", "1.......", "11.33...", "1133333.",
    "1133333.", "11.33...", "1.......", "........",
]
CRUISER = [
    "........", "11.3....", "1133333.", "11333333",
    "11333333", "1133333.", "11.3....", "........",
]
LASER = [
    "........", "........", "........", "..2332..",
    "..2332..", "........", "........", "........",
]
BOOM1 = [
    "........", "........", "...3....", "..323...",
    "...3....", "........", "........", "........",
]
BOOM2 = [
    "........", "..3..3..", "...22...", ".3.33.3.",
    "...22...", "..3..3..", "........", "........",
]
BOOM3 = [
    "3......3", "..3..3..", "....2...", "3.2..2.3",
    "...2....", "..3..3..", "3......3", "........",
]
MOON_L = [
    "........", "..3322..", ".333222.", ".332222.",
    ".222211.", ".222111.", "..2211..", "........",
]
MOON_M = [
    "........", "........", "...33...", "..3322..",
    "..3221..", "...21...", "........", "........",
]
MOON_S = [
    "........", "........", "........", "...3....",
    "..322...", "...2....", "........", "........",
]
TURRET = [
    "........", "....3...", "...33...", "..3333..",
    "..3333..", ".333333.", "33333333", "........",
]


def encode(rows):
    assert len(rows) == 8, rows
    out = []
    for r in rows:
        assert len(r) == 8, r
        lo = hi = 0
        for x, ch in enumerate(r):
            c = 0 if ch == "." else int(ch)
            lo |= (c & 1) << (7 - x)
            hi |= ((c >> 1) & 1) << (7 - x)
        out += [lo, hi]
    return out


def emit(name, tiles):
    lines = [f"static const uint8_t {name}[] = {{"]
    for tname, rows in tiles:
        data = encode(rows)
        lines.append("    /* %s */ " % tname + ", ".join("0x%02X" % b for b in data) + ",")
    lines.append("};")
    return "\n".join(lines)


here = os.path.dirname(os.path.abspath(__file__))
out_path = os.path.join(here, "..", "tiles_data.h")
with open(out_path, "w") as f:
    f.write("/* GENERATED by tools/gen_tiles.py - edit the script, not this file. */\n")
    f.write("#ifndef TILES_DATA_H\n#define TILES_DATA_H\n#include <stdint.h>\n\n")
    f.write("#define UI_TILE_COUNT %d\n\n" % len(UI_TILES))
    f.write(emit("ui_tiles", UI_TILES) + "\n\n")
    f.write(emit("cursor_tile", [("CURSOR", CURSOR), ("SHIP A", SHIP_A), ("SHIP B", SHIP_B), ("FIGHTER", FIGHTER), ("DESTROYER", DESTROYER), ("CRUISER", CRUISER), ("LASER", LASER), ("BOOM1", BOOM1), ("BOOM2", BOOM2), ("BOOM3", BOOM3), ("TURRET", TURRET), ("MOON L", MOON_L), ("MOON M", MOON_M), ("MOON S", MOON_S)]) + "\n\n#endif\n")

print("wrote", os.path.normpath(out_path), "-", len(UI_TILES), "ui tiles")
for name, rows in UI_TILES[:14]:
    print(name)
    for r in rows:
        print("   ", r.replace(".", " "))
