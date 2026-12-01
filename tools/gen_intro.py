#!/usr/bin/env python3
"""Orion GB intro cinematic data. Writes intro_data.h (used by scr_intro.c).

Contents: sprite art (ship, flame, pod, stars) and the intro score.
The score is four flat channel streams of (note, frames) pairs, played once, frame by frame, by the
intro screen itself (it does not use the vblank player in music.c, so the data can live in the
intro's own ROM bank).  Pitch index: C2 = 1 ... B7 = 72, 0 = rest.
Noise channel ids: 1 kick, 2 snare, 3 hat, 4 open hat, 5 rumble, 6 whoosh (sweeps up), 7 boom, 8 engine hum.
Timeline: 13 bars x 128 frames.  Shots change on bar lines: 1-3 deep space, 4-6 approach,
7-9 the planet, 10-12 orbit and colony drop, 13 title card."""
import math, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
SEMI = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
BAR = 128

def raw(name):
    m = re.match(r'^([A-G])([#b]?)(\d)$', name)
    s = SEMI[m.group(1)] + (1 if m.group(2) == '#' else -1 if m.group(2) == 'b' else 0)
    return (int(m.group(3)) - 2) * 12 + s + 1

def N(name):
    v = raw(name)
    assert 1 <= v <= 72, name
    return v

def B(name):                       # wave channel plays an octave low: store an octave up
    v = raw(name) + 12
    assert 1 <= v <= 72, name
    return v

def tile(rows):
    assert len(rows) == 8 and all(len(r) == 8 for r in rows), rows
    out = []
    for r in rows:
        lo = hi = 0
        for ch in r:
            c = 0 if ch == '.' else int(ch)
            lo = (lo << 1) | (c & 1)
            hi = (hi << 1) | (c >> 1)
        out += [lo, hi]
    return out

# ---------------------------------------------------------------- ship: 24x16, nose to the right
def ship_rows():
    """24x16 top-down ship, nose to the right: swept wings, canopy, twin engines.  Top half is lit, bottom half shaded."""
    W, H = 24, 16
    top = [['.'] * W for _ in range(8)]            # rows 0..7, row 7 is next to the axis
    def half(x):                                    # fuselage half-width in pixels
        if x < 2: return 2
        if x <= 13: return 3
        if x <= 17: return 3
        if x <= 19: return 2
        if x <= 21: return 1
        return 1 if x == 22 else 0
    for x in range(W):
        h = half(x)
        for k in range(h):
            top[7 - k][x] = '3' if k == h - 1 else '2'
    # swept wings: leading edge runs from the hull at x=17 out to the tip at (6,0)
    for x in range(5, 18):
        ylead = max(0, round((x - 6) * 7 / 11 * 0.7)) if x > 6 else 0
        ylead = min(ylead, 7 - half(x))
        for y in range(ylead, 7 - half(x) + 1):
            if y > 7: continue
            top[y][x] = '2'
        if 0 <= ylead <= 7: top[ylead][x] = '3'
    for y in range(0, 7):
        if top[y][5] != '.': top[y][5] = '1'
    # canopy and engine pods
    for x, y, c in [(14, 7, '1'), (15, 7, '1'), (16, 7, '1'), (17, 7, '1'), (18, 7, '1'), (15, 6, '3'), (16, 6, '1'), (17, 6, '1')]:
        top[y][x] = c
    for x in range(0, 3):
        for y in range(4, 8): top[y][x] = '1'
    top[5][3] = '1'; top[4][4] = '1'
    shade = {'3': '2', '2': '1', '1': '1', '.': '.'}
    rows = [''.join(r) for r in top] + [''.join(shade[c] for c in r) for r in reversed(top)]
    return rows

def ship_tiles():
    rows = ship_rows()
    out = []
    for ty in range(2):
        for tx in range(3):
            out.append(tile([rows[ty * 8 + r][tx * 8:tx * 8 + 8] for r in range(8)]))
    return out, rows

TINY_SHIP = ["........", "........", "..1.....", ".222..2.", "13333332", ".222..2.", "..1.....", "........"]
FLAME_A = ["........", "........", "....1...", "..1223.3", ".12333.3", "..1223.3", "....1...", "........"]
FLAME_B = ["........", "........", "......1.", "...12233", "..123333", "...12233", "......1.", "........"]
POD     = ["........", "...22...", "..2332..", "..3333..", "..2332..", "...22...", "...11...", "........"]
BURST   = ["3..1.2..", ".3.1.3..", "..333...", "11333311", "..333...", ".3.2.3..", "3..1..3.", "........"]
GLINT   = ["........", "...3....", "...3....", ".33333..", "...3....", "...3....", "........", "........"]
STAR_DOT  = ["........", "........", "........", "...3....", "........", "........", "........", "........"]
STAR_DIM  = ["........", "........", "........", "...2....", "........", "........", "........", "........"]
STAR_S4   = ["........", "........", "........", "..1233..", "........", "........", "........", "........"]
STAR_S8   = ["........", "........", "........", "11223333", "........", "........", "........", "........"]


# ---------------------------------------------------------------- planets, shaded offline (ROM is plentiful, the CPU is not)
BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]

def _hash(ix, iy, seed):
    h = (ix * 374761393 + iy * 668265263 + seed * 144665) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0

def vnoise(x, y, seed):
    ix, iy = math.floor(x), math.floor(y)
    fx, fy = x - ix, y - iy
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy)
    a = _hash(ix, iy, seed); b = _hash(ix + 1, iy, seed); c = _hash(ix, iy + 1, seed); d = _hash(ix + 1, iy + 1, seed)
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy

def fbm(x, y, seed):
    return 0.55 * vnoise(x, y, seed) + 0.3 * vnoise(x * 2.1, y * 2.1, seed + 7) + 0.15 * vnoise(x * 4.3, y * 4.3, seed + 13)

def sphere(W, H, cx, cy, R, seed=1, bands=5.0, rim=True, swirl=1.0, light=(-0.55, -0.5, 0.67)):
    """levels 0 (space) .. 3 for a W x H pixel block: dithered diffuse light, banded cloud tops with turbulence."""
    ln = math.sqrt(sum(v * v for v in light)); L = [v / ln for v in light]
    grid = [[0] * W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d2 = dx * dx + dy * dy
            if d2 >= R * R: continue
            nz = math.sqrt(R * R - d2)
            nx, ny, nzz = dx / R, dy / R, nz / R
            diff = max(0.0, nx * L[0] + ny * L[1] + nzz * L[2])
            # cloud bands: latitude with turbulence along the bands
            warp = (fbm(dx / R * 3 + seed, dy / R * 3, seed) - 0.5) * 2.2 * swirl
            tex = 0.5 + 0.5 * math.sin((ny * bands + warp) * math.pi)
            tex = 0.55 * tex + 0.45 * fbm(dx / R * 5, dy / R * 5, seed + 3)
            inten = 0.13 + diff * (0.5 + 0.55 * tex)
            lev = inten * 3.0 + (BAYER[(y & 3) * 4 + (x & 3)] - 7.5) / 16 * 0.9
            v = 1 if lev < 1.4 else (2 if lev < 2.3 else 3)
            if rim and nzz < 0.16 and diff > 0.05: v = 3
            grid[y][x] = v
    return grid

def grid_tiles(grid):
    H, W = len(grid), len(grid[0])
    assert W % 8 == 0 and H % 8 == 0
    out = []
    for ty in range(H // 8):
        for tx in range(W // 8):
            rows = [''.join('.' if grid[ty * 8 + r][tx * 8 + c] == 0 else str(grid[ty * 8 + r][tx * 8 + c]) for c in range(8)) for r in range(8)]
            out.append(tile(rows))
    return out

def planets():
    return {
        'p0': sphere(24, 24, 12, 12, 10, seed=3, bands=3.0, rim=False),
        'p1': sphere(48, 48, 24, 24, 24, seed=5, bands=4.0),
        'p2': sphere(80, 80, 40, 40, 40, seed=5, bands=5.0),
        'hz': sphere(160, 48, 80, 262, 256, seed=9, bands=40.0, swirl=1.6),
    }

# ---------------------------------------------------------------- score
def ch(*items):
    out = []
    for n, d in items:
        out.append((n, d))
    return out

def total(c):
    return sum(d for _, d in c)

def split(c, mx=120):               # keep every length < 255 and a little under a bar
    out = []
    for n, d in c:
        while d > mx:
            out.append((n, mx)); d -= mx
        out.append((n, d))
    return out

def P(n, d):                        # note by name
    return (0 if n == 0 else N(n), d)

def arp(chord, step=8, order=(0, 1, 2, 1, 2, 3, 2, 1), bars=1):
    out = []
    for _ in range(bars * BAR // (step * len(order))):
        for i in order:
            out.append((N(chord[i]), step))
    return out

def score():
    # chords per bar (S2 = bars 4..6)
    chords = {
        'Dm': ['D3', 'F3', 'A3', 'D4'], 'Bb': ['Bb2', 'D3', 'F3', 'Bb3'], 'Gm': ['G2', 'Bb2', 'D3', 'G3'],
        'A': ['A2', 'C#3', 'E3', 'A3'], 'F': ['F2', 'A2', 'C3', 'F3'], 'C': ['C3', 'E3', 'G3', 'C4'],
        'D': ['D3', 'F#3', 'A3', 'D4'],
    }
    roots = {'Dm': 'D2', 'Bb': 'Bb1', 'Gm': 'G1', 'A': 'A1', 'F': 'F2', 'C': 'C2', 'D': 'D2'}
    fifths = {'Dm': 'A2', 'Bb': 'F2', 'Gm': 'D2', 'A': 'E2', 'F': 'C3', 'C': 'G2', 'D': 'A2'}
    octs = {'Dm': 'D3', 'Bb': 'Bb2', 'Gm': 'G2', 'A': 'A2', 'F': 'F3', 'C': 'C3', 'D': 'D3'}

    # --- lead (pulse 1), 13 bars
    lead = []
    lead += [(0, BAR)]                                              # 1  silence, engines hum
    lead += [(0, 64), P('A4', 32), P('D5', 32)]                     # 2
    lead += [P('F5', 64), P('E5', 32), P('D5', 32)]                 # 3
    lead += [P('D5', 48), P('C5', 16), P('Bb4', 32), P('D5', 32)]   # 4  Bb
    lead += [P('Bb4', 32), P('D5', 32), P('G5', 64)]                # 5  Gm
    lead += [P('F5', 48), P('E5', 16), P('C#5', 32), P('E5', 32)]   # 6  A
    lead += [P('A5', 48), P('G5', 16), P('F5', 32), P('D5', 32)]    # 7  Dm
    lead += [P('D5', 32), P('F5', 32), P('Bb5', 64)]                # 8  Bb
    lead += [P('A5', 32), P('G5', 32), P('F5', 32), P('E5', 32)]    # 9  F | C
    lead += [P('D5', 64), P('Bb4', 32), P('D5', 32)]                # 10 Gm
    drop = [(58 - i, 3) for i in range(24)]                         # the colony pod falling (sound effect)
    lead += [(0, 28)] + drop + [(0, 28)]                            # 11 A
    lead += [P('F5', 32), P('A5', 32), P('D6', 64)]                 # 12 Dm
    lead += [P('D6', BAR)]                                          # 13 D major
    # --- harmony (pulse 2)
    h = []
    h += [P('D4', BAR)]
    h += [P('A3', BAR)]
    h += [P('D4', BAR)]
    for c in ('Bb', 'Gm', 'A', 'Dm', 'Bb'):                         # bars 4..8
        h += arp(chords[c])
    h += arp(chords['F'], order=(0, 1, 2, 1))[:8] + arp(chords['C'], order=(0, 1, 2, 1))[:8]   # bar 9
    for c in ('Gm', 'A', 'Dm'):                                     # bars 10..12 (slower arps)
        h += arp(chords[c], step=16, order=(0, 1, 2, 3, 2, 1, 2, 1))
    h += [P('F#5', BAR)]                                            # 13 major third, the Picardy payoff
    # --- bass (wave)
    bs = []
    for c in ('Dm', 'Dm', 'Dm'):
        bs += [(B(roots[c]), 64), (B(roots[c]), 64)]
    for c in ('Bb', 'Gm', 'A', 'Dm', 'Bb'):
        bs += [(B(roots[c]), 32), (B(roots[c]), 16), (B(octs[c]), 16), (B(roots[c]), 32), (B(fifths[c]), 32)]
    bs += [(B(roots['F']), 32), (B(octs['F']), 32), (B(roots['C']), 32), (B(fifths['C']), 32)]   # 9
    for c in ('Gm', 'A', 'Dm'):
        bs += [(B(roots[c]), 64), (B(fifths[c]), 64)]
    bs += [(B('D2'), BAR)]
    # --- noise: drums and effects
    kick_hat = [(1, 8), (0, 24), (3, 8), (0, 24), (1, 8), (0, 24), (3, 8), (0, 24)]
    drive = [(1, 8), (0, 8), (3, 8), (0, 8), (2, 8), (0, 8), (3, 8), (0, 8)] * 2
    nz = []
    nz += [(8, 8), (0, 24)] * 4                                     # 1 engine thrum
    nz += [(8, 8), (0, 24)] * 4                                     # 2
    nz += [(8, 8), (0, 24)] * 4                                     # 3
    nz += [(6, 48), (0, 80)]                                        # 4 whoosh: the ship arrives
    nz += kick_hat                                                  # 5
    nz += kick_hat                                                  # 6
    nz += drive                                                     # 7
    nz += drive                                                     # 8
    nz += drive[:12] + [(6, 32)]                                    # 9  (96 frames of beat, then warp)
    nz += [(5, 120), (0, 8)]                                        # 10 calm
    nz = split(nz)
    return dict(lead=lead, harm=h, bass=bs, noise=nz)

def build():
    sc = score()
    nz = sc['noise']
    # drop whatever was generated past bar 10, then lay bars 11..13 by hand
    out, pos = [], 0
    for k, d in nz:
        if pos >= 10 * BAR: break
        out.append((k, d)); pos += d
    assert pos == 10 * BAR, pos
    out += [(3, 8), (0, 48), (3, 8), (0, 36)]                       # bar 11 up to the landing (frame 1380 = 100 into the bar)
    out += [(7, 28)]                                                # boom
    out += [(5, 100), (0, 28)]                                      # bar 12: low rumble fades
    out += [(0, BAR)]                                               # bar 13
    sc['noise'] = split(out)
    for name in ('lead', 'harm', 'bass', 'noise'):
        sc[name] = split(sc[name])
        assert total(sc[name]) == 13 * BAR, (name, total(sc[name]))
    return sc

def pack(c):
    data = []
    for n, d in c:
        assert 0 <= n < 255 and 1 <= d < 255, (n, d)
        data += [n, d]
    data.append(0xFF)
    return data

def reg(n):                         # period register for pitch index n (C2 = 1)
    midi = 36 + (n - 1)
    f = 440.0 * 2 ** ((midi - 69) / 12)
    return int(round(2048 - 131072 / f))

def emit():
    out = ["/* GENERATED by tools/gen_intro.py - edit the script, not this file. */",
           "#ifndef INTRO_DATA_H", "#define INTRO_DATA_H", "#include <stdint.h>", ""]
    st, srows = ship_tiles()
    flat = []
    # sprite tile table: ship(6) flame a/b, tiny ship, pod, burst, glint, star dot/dim/s4/s8
    allt = st + [tile(FLAME_A), tile(FLAME_B), tile(TINY_SHIP), tile(POD), tile(BURST), tile(GLINT),
                 tile(STAR_DOT), tile(STAR_DIM), tile(STAR_S4), tile(STAR_S8)]
    for t in allt: flat += t
    out.append("#define IT_SHIP 0      /* 6 tiles, 3 wide x 2 high */")
    out.append("#define IT_FLAME_A 6\n#define IT_FLAME_B 7\n#define IT_TINY 8\n#define IT_POD 9\n#define IT_BURST 10\n#define IT_GLINT 11")
    out.append("#define IT_STAR_DOT 12\n#define IT_STAR_DIM 13\n#define IT_STAR_S4 14\n#define IT_STAR_S8 15\n#define IT_COUNT %d" % len(allt))
    out.append("static const uint8_t intro_tiles[] = { %s };" % ", ".join(str(x) for x in flat))
    pl = planets()
    for name, grid in pl.items():
        t = [b for tl in grid_tiles(grid) for b in tl]
        out.append("static const uint8_t intro_%s[] = { %s };   /* %d tiles */" % (name, ", ".join(str(x) for x in t), len(t) // 16))
    open('/tmp/planet_preview.txt', 'w').write("\n".join(''.join(' .:#'[v] if False else ' -=#'[v] for v in row) for row in pl['p2']))
    globals()['PLANETS'] = pl
    sc = build()
    total_bytes = 0
    for name in ('lead', 'harm', 'bass', 'noise'):
        d = pack(sc[name]); total_bytes += len(d)
        out.append("static const uint8_t intro_%s[] = { %s };" % (name, ", ".join(str(x) for x in d)))
    out.append("static const uint16_t intro_pitch[72] = { %s };" % ", ".join(str(reg(n)) for n in range(1, 73)))
    wave = [min(15, i) if i < 16 else min(15, 31 - i) for i in range(32)]
    out.append("static const uint8_t intro_wave[16] = { %s };" % ", ".join("0x%02X" % ((wave[i] << 4) | wave[i + 1]) for i in range(0, 32, 2)))
    out.append("")
    out.append("#endif")
    open(os.path.join(HERE, '..', 'intro_data.h'), 'w').write("\n".join(out) + "\n")
    return total_bytes, len(flat), srows

if __name__ == '__main__':
    b, t, rows = emit()
    print("intro_data.h: score %d bytes, tiles %d bytes" % (b, t))
    for r in rows: print(r.replace('.', ' '))
