#!/usr/bin/env python3
"""Race portraits, 32x32 px (4x4 tiles), 4 colors each. Writes portrait_data.h and tools/portrait_preview.png.
Colors: 0 backdrop, 1 shadow/dark features, 2 base, 3 highlight."""
import math, os, random, struct, zlib
HERE = os.path.dirname(os.path.abspath(__file__))
N = 32
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

PAL = {
    "TERRAN":    [(2, 4, 10), (11, 7, 5),  (24, 17, 12), (30, 25, 20)],
    "COGWRIGHT": [(1, 3, 7),  (7, 9, 15),  (16, 19, 26), (28, 31, 31)],
    "SSKAR":     [(1, 5, 3),  (4, 11, 6),  (10, 21, 9),  (27, 30, 10)],
    "URSARI":    [(4, 3, 8),  (8, 4, 3),   (18, 11, 6),  (28, 21, 14)],
    "PANTHARI":  [(6, 2, 3),  (10, 5, 2),  (26, 17, 6),  (31, 28, 16)],
    "CORVARI":   [(3, 2, 9),  (5, 6, 17),  (13, 17, 27), (31, 26, 8)],
}
ORDER = ["TERRAN", "COGWRIGHT", "SSKAR", "URSARI", "PANTHARI", "CORVARI"]

class Canvas:
    def __init__(s):
        s.p = [[0] * N for _ in range(N)]
    def set(s, x, y, c):
        if 0 <= x < N and 0 <= y < N: s.p[y][x] = c
    def rect(s, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1): s.set(x, y, c)
    def ellipse(s, cx, cy, rx, ry, base, shade=True, hi=True, rim_dark=True):
        for y in range(N):
            for x in range(N):
                dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
                d = dx * dx + dy * dy
                if d > 1: continue
                c = base
                if shade:
                    nz = math.sqrt(max(0, 1 - d))
                    lam = -0.55 * dx - 0.55 * dy + 0.63 * nz
                    t = BAYER[y % 4][x % 4] / 16.0
                    if lam < 0.15 + 0.3 * t and base > 1: c = base - 1
                    elif hi and lam > 0.82 + 0.1 * (1 - t) and base < 3: c = base + 1
                    if rim_dark and d > 0.86 and base > 1 and t < 0.6: c = max(1, c - 1)
                s.set(x, y, c)
    def line(s, x0, y0, x1, y1, c):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for i in range(n + 1):
            s.set(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), c)
    def stars(s, seed):
        r = random.Random(seed)
        for _ in range(7):
            x, y = r.randrange(N), r.randrange(N)
            if s.p[y][x] == 0: s.p[y][x] = 1

def terran(m=1):
    c = Canvas(); c.stars(1)
    c.ellipse(16, 40, 14, 12, 2)                       # shoulders
    c.rect(4, 30, 27, 31, 1)                           # uniform
    c.rect(14, 24, 18, 30, 2); c.rect(14, 28, 18, 30, 1)   # neck
    c.line(12, 29, 16, 31, 3); c.line(20, 29, 16, 31, 3)   # collar
    c.ellipse(16, 17, 9, 11, 2, shade=False)           # face
    for y in range(8, 28):                             # soft shadow on the right cheek
        for x in range(22, 26):
            if c.p[y][x] == 2 and (x + y) % 2 == 0 and x > 22 + (y > 22): c.p[y][x] = 1
    for y in range(12, 24):                            # highlight on the left cheek
        for x in range(9, 12):
            if c.p[y][x] == 2 and (x + y) % 2 == 0: c.p[y][x] = 3
    c.ellipse(16, 9, 10, 6, 1, shade=False)            # hair cap
    c.rect(6, 9, 8, 16, 1); c.rect(24, 9, 26, 16, 1)   # hair sides
    c.rect(9, 10, 16, 11, 1); c.rect(17, 10, 21, 10, 1)    # side-swept fringe
    for x in (11, 12, 19, 20):                         # eyes
        c.set(x, 16, 1)
    c.set(11, 15, 3); c.set(19, 15, 3)
    if m == 0: c.line(10, 13, 13, 15, 1); c.line(22, 13, 19, 15, 1)   # angry brows
    elif m == 2: c.line(10, 13, 13, 13, 1); c.line(19, 13, 22, 13, 1)  # raised brows
    else: c.line(10, 14, 13, 14, 1); c.line(19, 14, 22, 14, 1)   # brows
    c.set(16, 19, 1); c.set(16, 20, 1); c.set(15, 21, 1)  # nose
    if m == 0: c.line(13, 24, 19, 24, 1); c.set(12, 25, 1); c.set(20, 25, 1)   # frown
    elif m == 2: c.line(12, 24, 20, 24, 1); c.set(11, 23, 1); c.set(21, 23, 1); c.line(13, 25, 19, 25, 3)   # grin
    else: c.line(13, 24, 19, 24, 1); c.set(12, 23, 1); c.set(20, 23, 1)  # smile
    return c

def cogwright(m=1):
    c = Canvas(); c.stars(2)
    c.rect(2, 29, 29, 31, 2); c.rect(2, 31, 29, 31, 1)  # shoulders
    c.rect(12, 24, 19, 29, 1); c.rect(12, 25, 19, 25, 2); c.rect(12, 27, 19, 27, 2)  # neck rings
    c.rect(7, 7, 24, 24, 2)                            # head block
    for i in range(18):                                # bevel
        c.set(7 + i, 7, 3); c.set(7, 7 + i, 3); c.set(24, 7 + i, 1); c.set(7 + i, 24, 1)
    c.rect(8, 8, 23, 8, 3)
    c.rect(9, 12, 22, 18, 1)                           # visor
    c.rect(11, 14, 13, 16, 3); c.rect(18, 14, 20, 16, 3)   # eyes
    c.set(12, 15, 1); c.set(19, 15, 1)
    if m == 0:                                         # angry: slanted dark lids, red-hot look
        c.line(11, 14, 13, 16, 1); c.line(20, 14, 18, 16, 1); c.set(11, 14, 1); c.set(20, 14, 1)
        c.rect(9, 12, 22, 12, 3)
    elif m == 2:                                       # happy: arched eyes
        c.rect(11, 14, 13, 16, 1); c.rect(18, 14, 20, 16, 1)
        c.line(11, 16, 12, 14, 3); c.line(12, 14, 13, 16, 3); c.line(18, 16, 19, 14, 3); c.line(19, 14, 20, 16, 3)
    for x in range(10, 22, 2): c.rect(x, 21, x, 23, 1)     # grille
    if m == 2: c.rect(10, 21, 21, 21, 3); c.rect(10, 23, 21, 23, 3)   # lit grille
    if m == 0: c.rect(10, 22, 21, 22, 3)
    c.rect(15, 3, 16, 6, 1); c.rect(14, 1, 17, 3, 3)       # antenna
    c.rect(5, 12, 6, 19, 1); c.rect(25, 12, 26, 19, 1)     # ear bolts
    c.set(8, 9, 1); c.set(23, 9, 1); c.set(8, 23, 3); c.set(23, 23, 3)   # rivets
    return c

def sskar(m=1):
    c = Canvas(); c.stars(3)
    c.ellipse(16, 42, 13, 13, 2)                       # shoulders
    for x in range(5, 28, 3): c.set(x, 31, 1); c.set(x + 1, 30, 3)   # scale collar
    c.ellipse(16, 15, 9, 11, 2)                        # skull
    c.ellipse(16, 22, 6, 8, 2, hi=False)               # snout
    for i, (x, h) in enumerate([(9, 4), (12, 6), (16, 8), (20, 6), (23, 4)]):   # crest
        c.line(x, 6, x, 6 - h, 3); c.set(x, 6 - h, 3)
        c.set(x - 1 if i < 2 else x + 1, 6, 1)
    for (ex) in (9, 22):                               # eyes
        c.ellipse(ex, 13, 2.6, 2.6, 3, shade=False); c.rect(ex - 1, 11, ex - 1, 15, 1) if False else None
        c.rect(ex, 11, ex, 15, 1)                      # slit pupil
    c.set(14, 20, 1); c.set(18, 20, 1)                 # nostrils
    if m == 0:                                         # snarl: open jaw, bared teeth
        c.line(11, 24, 21, 24, 1); c.rect(12, 25, 20, 27, 1)
        for x in range(12, 21, 2): c.set(x, 25, 3); c.set(x, 27, 3)
        c.line(7, 9, 11, 12, 1); c.line(24, 9, 20, 12, 1)
    elif m == 2:                                       # content: upturned mouth, soft eyes
        c.line(11, 25, 21, 25, 1); c.set(10, 24, 1); c.set(22, 24, 1)
        for x in range(12, 21, 2): c.set(x, 26, 3)
    else:
        c.line(11, 25, 21, 25, 1)                      # mouth
        for x in range(12, 21, 2): c.set(x, 26, 3)     # teeth
    for (x, y) in [(13, 9), (19, 9), (11, 17), (21, 17), (16, 12), (14, 15), (18, 15)]:
        c.set(x, y, 1)                                 # scale spots
    return c

def ursari(m=1):
    c = Canvas(); c.stars(4)
    c.ellipse(16, 42, 15, 13, 2)                       # big shoulders
    c.ellipse(7, 9, 4.5, 4.5, 2); c.ellipse(25, 9, 4.5, 4.5, 2)    # ears
    c.ellipse(7, 9, 2.2, 2.2, 1, shade=False); c.ellipse(25, 9, 2.2, 2.2, 1, shade=False)
    c.ellipse(16, 17, 11, 10, 2)                       # head
    c.ellipse(16, 22, 6, 5, 3, hi=False)               # muzzle
    c.ellipse(16, 20, 2.4, 1.6, 1, shade=False)        # nose
    c.set(15, 19, 3)
    c.rect(11, 14, 12, 15, 1); c.rect(20, 14, 21, 15, 1)   # eyes
    c.set(11, 14, 3); c.set(20, 14, 3)
    if m == 2:
        c.line(16, 21, 16, 23, 1); c.line(12, 23, 16, 25, 1); c.line(20, 23, 16, 25, 1)   # smile
        c.line(9, 12, 12, 12, 1); c.line(23, 12, 20, 12, 1)
    elif m == 0:
        c.line(16, 21, 16, 23, 1); c.line(12, 26, 16, 23, 1); c.line(20, 26, 16, 23, 1)   # growl
        c.set(13, 25, 3); c.set(19, 25, 3)
        c.line(9, 11, 12, 14, 1); c.line(23, 11, 20, 14, 1)
    else:
        c.line(16, 21, 16, 23, 1); c.line(13, 25, 16, 23, 1); c.line(19, 25, 16, 23, 1)   # mouth
        c.line(9, 12, 12, 13, 1); c.line(23, 12, 20, 13, 1)    # heavy brows
    return c

def panthari(m=1):
    c = Canvas(); c.stars(5)
    c.ellipse(16, 42, 14, 13, 2)                       # shoulders
    for x in range(6, 27, 4): c.set(x, 31, 1); c.set(x + 1, 30, 1)   # fur collar
    for sx in (1, -1):                                 # pointed ears
        bx = 16 + sx * 8
        for y in range(2, 11):
            w = (y - 2) // 2
            for x in range(bx - w * (1 if sx > 0 else 0) - (0 if sx > 0 else w), bx + (w if sx > 0 else 0) + 1):
                c.set(x, y, 2)
        c.line(bx + sx * 1, 6, bx, 9, 1)
    c.ellipse(16, 17, 11, 10, 2)                       # head
    for y in range(8, 14):                             # stripes on the brow
        c.set(16, y, 1); c.set(13, y + 1, 1) if y % 2 == 0 else None; c.set(19, y + 1, 1) if y % 2 == 0 else None
    c.line(6, 15, 9, 16, 1); c.line(26, 15, 23, 16, 1)  # cheek stripes
    c.line(6, 19, 9, 19, 1); c.line(26, 19, 23, 19, 1)
    c.ellipse(16, 23, 6, 4.5, 3, hi=False)             # muzzle
    for ex in (11, 21):                                # slit eyes
        c.rect(ex - 2, 14, ex + 2, 16, 3)
        c.rect(ex, 14, ex, 16, 1)
        c.set(ex - 2, 14, 1); c.set(ex + 2, 14, 1)
    c.rect(15, 19, 17, 20, 1); c.set(16, 21, 1)        # nose
    if m == 2:
        c.line(16, 21, 16, 22, 1); c.line(12, 22, 16, 24, 1); c.line(20, 22, 16, 24, 1)   # smile
    elif m == 0:
        c.line(16, 21, 16, 22, 1); c.line(12, 26, 16, 22, 1); c.line(20, 26, 16, 22, 1)   # snarl
        c.rect(13, 24, 13, 26, 3); c.rect(19, 24, 19, 26, 3); c.rect(15, 24, 17, 24, 3)   # big fangs
        c.line(9, 12, 13, 14, 1); c.line(23, 12, 19, 14, 1)
    else:
        c.line(16, 21, 16, 22, 1); c.line(12, 25, 16, 22, 1); c.line(20, 25, 16, 22, 1)   # mouth
        c.set(13, 24, 3); c.set(19, 24, 3)             # fangs
    return c

def corvari(m=1):
    c = Canvas(); c.stars(6)
    c.ellipse(16, 42, 14, 13, 2)                       # shoulders
    for x in range(5, 28, 3): c.set(x, 31, 1); c.set(x + 1, 30, 3)   # feather collar
    for i, (x, h) in enumerate([(9, 5), (12, 8), (16, 10), (20, 8), (23, 5)]):   # crest
        c.line(x, 8, x - (1 if x < 16 else -1 if x > 16 else 0), 8 - h, 2)
        c.line(x + 1, 8, x + (0 if x < 16 else 2 if x > 16 else 1), 8 - h, 3)
    c.ellipse(16, 17, 10, 10, 2)                       # head
    for ex in (10, 22):                                # round eyes
        c.ellipse(ex, 14, 3, 3, 3, shade=False)
        c.rect(ex - 1, 13, ex, 15, 1)
    if m == 0:
        c.line(6, 9, 12, 13, 1); c.line(26, 9, 20, 13, 1); c.rect(8, 13, 11, 13, 1); c.rect(21, 13, 24, 13, 1)
    elif m == 2:
        c.line(6, 10, 11, 9, 1); c.line(26, 10, 21, 9, 1)
        c.set(10, 14, 3); c.set(22, 14, 3)
    else:
        c.line(6, 11, 11, 12, 1); c.line(26, 11, 21, 12, 1)    # brow feathers
    for y in range(17, 28):                            # beak
        w = max(0, (27 - y) // 2 + (1 if y < 22 else 0))
        w = 4 - (y - 17) * 4 // 11
        for x in range(16 - w, 16 + w + 1): c.set(x, y, 3)
        c.set(16 - w, y, 1) if w else None
    c.line(16, 17, 16, 27, 1)                          # beak ridge
    c.set(15, 19, 1); c.set(17, 19, 1)                 # nostrils
    for (x, y) in [(7, 20), (8, 23), (25, 20), (24, 23), (12, 7), (20, 7)]: c.set(x, y, 1)   # feather flecks
    return c

def tiles(cv):
    out = []
    for ty in range(4):
        for tx in range(4):
            for row in range(8):
                lo = hi = 0
                for col in range(8):
                    v = cv.p[ty * 8 + row][tx * 8 + col]
                    lo |= (v & 1) << (7 - col); hi |= ((v >> 1) & 1) << (7 - col)
                out += [lo, hi]
    return out

def write_png(path, w, h, rows):
    raw = b"".join(b"\x00" + bytes(r) for r in rows)
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                           chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))

def main():
    makers = {"TERRAN": terran, "COGWRIGHT": cogwright, "SSKAR": sskar, "URSARI": ursari, "PANTHARI": panthari, "CORVARI": corvari}
    data = []; cvs = []; mood = []
    for name in ORDER:
        cv = makers[name](); cvs.append(cv); data += tiles(cv)
        mood += tiles(makers[name](0)) + tiles(makers[name](2))
    ml = ["/* GENERATED by tools/gen_portraits.py: per race hostile then friendly variants */", "#ifndef MOOD_DATA_H", "#define MOOD_DATA_H", "#include <stdint.h>",
          "static const uint8_t mood_tiles[%d] = {" % len(mood)]
    for i in range(0, len(mood), 16):
        ml.append("    " + ", ".join("0x%02X" % b for b in mood[i:i + 16]) + ",")
    ml += ["};", "#endif", ""]
    open(os.path.join(HERE, "..", "mood_data.h"), "w").write("\n".join(ml))
    allcv = [makers[n](k) for n in ORDER for k in (0, 1, 2)]
    lines = ["/* GENERATED by tools/gen_portraits.py */", "#ifndef PORTRAIT_DATA_H", "#define PORTRAIT_DATA_H", "#include <stdint.h>",
             "static const uint8_t portrait_tiles[%d] = {" % len(data)]
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join("0x%02X" % b for b in data[i:i + 16]) + ",")
    lines += ["};", "#endif", ""]
    open(os.path.join(HERE, "..", "portrait_data.h"), "w").write("\n".join(lines))
    S = 5; W = 18 * 32 * S + 17 * 6
    img = [bytearray(bytes((12, 12, 14)) * W) for _ in range(32 * S)]
    for k in range(18):
        name = ORDER[k // 3]
        pal = [tuple(min(255, v * 255 // 31) for v in c) for c in PAL[name]]
        for y in range(32):
            for x in range(32):
                col = bytes(pal[allcv[k].p[y][x]])
                for dy in range(S):
                    for dx in range(S):
                        o = (k * (32 * S + 6) + x * S + dx) * 3
                        img[y * S + dy][o:o + 3] = col
    write_png(os.path.join(HERE, "portrait_preview.png"), W, 32 * S, img)
    print("ok")
main()
