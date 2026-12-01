#!/usr/bin/env python3
"""
Orion GB art generator: planets and Saturn.

Run:  python3 tools/gen_art.py
Writes art_data.h (tile data used by art.c) and tools/art_preview.png.

Planets are 32x32 px (4x4 tiles), Saturn is 72x64 px (9x8 tiles). Both use
4-color tiles: color 0 = space, 1 = shadow, 2 = base, 3 = highlight/feature.
The actual colors come from the palettes defined in art.c (mirrored below
only for the preview image).
"""
import math, os, random, struct, zlib

HERE = os.path.dirname(os.path.abspath(__file__))

# ---- palettes (R,G,B 0..31) - keep in sync with art.c ----------------------
SPACE = (1, 1, 5)
PLANET_PAL = {
    "TERRAN": [(3, 5, 12), (6, 14, 27), (10, 24, 9)],
    "OCEAN":  [(2, 5, 14), (5, 12, 26), (20, 27, 31)],
    "DESERT": [(12, 6, 2), (24, 15, 6), (30, 25, 12)],
    "ICE":    [(8, 10, 18), (17, 22, 29), (29, 31, 31)],
    "BARREN": [(6, 6, 8), (14, 14, 16), (23, 22, 22)],
    "LAVA":   [(6, 1, 1), (18, 5, 2), (31, 22, 4)],
}
SATURN_PAL = [(9, 6, 3), (22, 16, 7), (31, 26, 15)]
PTYPES = ["TERRAN", "OCEAN", "DESERT", "ICE", "BARREN", "LAVA"]

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


# ---- noise ------------------------------------------------------------------
def hash3(ix, iy, iz, seed):
    h = (ix * 374761393 + iy * 668265263 + iz * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    h = (h ^ (h >> 13)) * 1274126177 & 0xFFFFFFFF
    h ^= h >> 16
    return (h & 0xFFFF) / 65535.0


def smooth(t):
    return t * t * (3 - 2 * t)


def vnoise(x, y, z, seed):
    ix, iy, iz = math.floor(x), math.floor(y), math.floor(z)
    fx, fy, fz = smooth(x - ix), smooth(y - iy), smooth(z - iz)
    def c(dx, dy, dz):
        return hash3(ix + dx, iy + dy, iz + dz, seed)
    def lerp(a, b, t):
        return a + (b - a) * t
    x00 = lerp(c(0, 0, 0), c(1, 0, 0), fx)
    x10 = lerp(c(0, 1, 0), c(1, 1, 0), fx)
    x01 = lerp(c(0, 0, 1), c(1, 0, 1), fx)
    x11 = lerp(c(0, 1, 1), c(1, 1, 1), fx)
    return lerp(lerp(x00, x10, fy), lerp(x01, x11, fy), fz)


def fbm(x, y, z, seed, octaves=4):
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        total += amp * vnoise(x, y, z, seed + o * 17)
        norm += amp
        x, y, z, amp = x * 2.03, y * 2.03, z * 2.03, amp * 0.5
    return total / norm


# ---- shading ------------------------------------------------------------------
LIGHT = (-0.55, -0.55, 0.63)
_l = math.sqrt(sum(c * c for c in LIGHT))
LIGHT = tuple(c / _l for c in LIGHT)


def shade(tone, lam, rim, x, y):
    """Darken `tone` (2 or 3) by 0..2 steps based on lighting, with ordered dither."""
    d = max(0.0, (0.60 - lam) / 0.60 * 2.1) + rim
    steps = int(d + BAYER[y % 4][x % 4] / 16.0)
    return max(1, tone - min(steps, 2))


PLANET_FRAMES = 10      # frames in one full rotation of a planet (planet / battle screens)


def planet_pixels(ptype, seed, theta=0.0):
    N = 32
    R = 15.6
    rnd = random.Random(seed)
    craters = []
    for _ in range(16):
        th, ph = rnd.uniform(0, 2 * math.pi), math.acos(rnd.uniform(-1, 1))
        craters.append(((math.sin(ph) * math.cos(th), math.cos(ph), math.sin(ph) * math.sin(th)), rnd.uniform(0.12, 0.30)))
    px = [[0] * N for _ in range(N)]
    for y in range(N):
        for x in range(N):
            dx, dy = x + 0.5 - N / 2, y + 0.5 - N / 2
            r2 = dx * dx + dy * dy
            if r2 > R * R:
                continue
            ux, ny = dx / R, dy / R
            uz = math.sqrt(max(0.0, 1 - ux * ux - ny * ny))
            lam = ux * LIGHT[0] + ny * LIGHT[1] + uz * LIGHT[2]          # lighting uses the fixed view...
            nx = ux * math.cos(theta) + uz * math.sin(theta)             # ...the surface texture is turned
            nz = -ux * math.sin(theta) + uz * math.cos(theta)
            rim = (math.sqrt(r2) / R) ** 8 * 0.9
            s = seed
            if ptype == "TERRAN":
                n = fbm(nx * 2.0 + 5, ny * 2.0 + 5, nz * 2.0 + 5, s)
                base = 3 if n > 0.53 else 2
            elif ptype == "OCEAN":
                n = fbm(nx * 2.0, ny * 2.0, nz * 2.0, s)
                base = 3 if math.sin(ny * 7 + n * 6) > 0.62 else 2
            elif ptype == "DESERT":
                n = fbm(nx * 2.4, ny * 1.2, nz * 2.4, s)
                base = 2 if math.sin(ny * 9 + n * 5) > 0.25 else 3
            elif ptype == "ICE":
                n = fbm(nx * 3, ny * 3, nz * 3, s)
                base = 2 if (abs(n - 0.5) < 0.035 or n > 0.68) else 3
            elif ptype == "BARREN":
                base = 2
                for (c, rad) in craters:
                    ang = math.acos(max(-1, min(1, nx * c[0] + ny * c[1] + nz * c[2])))
                    if ang < rad:
                        base = 1.5       # dark floor (handled below)
                        break
                    if ang < rad * 1.28 and lam > 0.2:
                        base = 3
                        break
            else:  # LAVA
                n = fbm(nx * 2.6, ny * 2.6, nz * 2.6, s)
                base = 3 if abs(n - 0.5) < 0.055 else 2
            if base == 1.5:
                t = 1
            elif ptype == "LAVA" and base == 3:
                t = 3 if lam > -0.2 else 3      # lava glows even in shadow
                t = max(2, t - (1 if lam < 0 and BAYER[y % 4][x % 4] > 9 else 0))
            else:
                t = shade(int(base), lam, rim, x, y)
            px[y][x] = t
    return px


SPIN_FRAMES = 16          # frames in one full rotation of Saturn (title screen)
# storms: (longitude centre x, latitude y, depth z) on the unit sphere, radius, tone (1 dark, 3 pale)
STORMS = [((0.50, 0.24, 0.83), 0.20, 1), ((-0.62, -0.30, 0.72), 0.17, 3), ((0.05, 0.55, 0.83), 0.13, 1)]


def saturn_pixels(theta=0.0):
    W, H = 72, 64
    cx, cy = 36.0, 32.0
    R = 18.5
    tilt = math.radians(-19)
    ct, st = math.cos(tilt), math.sin(tilt)
    px = [[0] * W for _ in range(H)]
    ring_front = [[0] * W for _ in range(H)]
    ring_back = [[0] * W for _ in range(H)]
    squash = 0.30
    for y in range(H):
        for x in range(W):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            rx = dx * ct + dy * st
            ry = -dx * st + dy * ct
            q = math.sqrt(rx * rx + (ry / squash) ** 2)
            tone = 0
            if 23.0 <= q <= 34.5:
                if 29.2 <= q <= 30.4:
                    tone = 0                       # Cassini gap
                elif q < 29.2:
                    tone = 2 if q < 26 else 3
                else:
                    tone = 3 if q < 33 else 2
            elif 20.5 <= q < 23.0:
                tone = 1 if (x + y) % 2 == 0 else 0   # faint inner ring
            if tone:
                if ry >= 0:
                    ring_front[y][x] = tone
                else:
                    ring_back[y][x] = tone
    for y in range(H):
        for x in range(W):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            r2 = dx * dx + dy * dy
            body = 0
            if r2 <= R * R:
                nx, ny = dx / R, dy / R
                nz = math.sqrt(max(0.0, 1 - nx * nx - ny * ny))
                lam = nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2]
                ct_, st_ = math.cos(theta), math.sin(theta)
                sx, sz = nx * ct_ + nz * st_, -nx * st_ + nz * ct_      # surface point, rotated about the polar axis
                n = fbm(sx * 1.0, ny * 6.0, sz * 1.0, 31, 3)
                band = math.sin(ny * 13 + n * 4)
                base = 3 if band > 0.25 else 2
                for (scx, scy, scz), srad, stone in STORMS:
                    d = math.sqrt((sx - scx) ** 2 + ((ny - scy) * 1.7) ** 2 + (sz - scz) ** 2)
                    if d < srad:
                        base = 3 if stone == 3 else 2
                        if stone == 1:
                            base = 2 if band > 0.25 else 1
                        break
                rim = (math.sqrt(r2) / R) ** 8 * 0.8
                body = shade(base, lam, rim, x, y)
            if ring_front[y][x]:
                px[y][x] = ring_front[y][x]
            elif body:
                px[y][x] = body
            elif ring_back[y][x]:
                px[y][x] = ring_back[y][x]
    return px, W, H


# ---- encoding -------------------------------------------------------------------
def to_tiles(px, W, H):
    tiles = []
    for ty in range(H // 8):
        for tx in range(W // 8):
            data = []
            for row in range(8):
                lo = hi = 0
                for col in range(8):
                    c = px[ty * 8 + row][tx * 8 + col]
                    lo |= (c & 1) << (7 - col)
                    hi |= ((c >> 1) & 1) << (7 - col)
                data += [lo, hi]
            tiles.append(data)
    return tiles


def c_array(name, tiles_list):
    flat = [b for t in tiles_list for b in t]
    lines = [f"static const uint8_t {name}[{len(flat)}] = {{"]
    for i in range(0, len(flat), 16):
        lines.append("    " + ", ".join("0x%02X" % b for b in flat[i:i + 16]) + ",")
    lines.append("};")
    return "\n".join(lines)


def rgb8(c):
    return tuple(min(255, v * 255 // 31) for v in c)


def write_png(path, w, h, rows):
    raw = b"".join(b"\x00" + bytes(r) for r in rows)
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    open(path, "wb").write(png)


def main():
    out = ["/* GENERATED by tools/gen_art.py - edit the script, not this file. */",
           "#ifndef ART_DATA_H", "#define ART_DATA_H", "#include <stdint.h>", ""]
    previews = []
    planet_tiles = []
    for i, name in enumerate(PTYPES):
        px = planet_pixels(name, 100 + i * 7)
        planet_tiles += to_tiles(px, 32, 32)
        previews.append((px, 32, 32, [SPACE] + PLANET_PAL[name]))
    out.append(c_array("planet_tiles", [planet_tiles[i:i + 1][0] for i in range(len(planet_tiles))]))
    out.append("")
    # planet rotation frames
    pf = ["/* GENERATED by tools/gen_art.py - planet rotation frames */", "#ifndef PLANET_SPIN_DATA_H",
          "#define PLANET_SPIN_DATA_H", "#include <stdint.h>", "", "#define PLANET_FRAMES %d" % PLANET_FRAMES]
    allf = []
    for i, name in enumerate(PTYPES):
        for k in range(PLANET_FRAMES):
            allf += to_tiles(planet_pixels(name, 100 + i * 7, 2 * math.pi * k / PLANET_FRAMES), 32, 32)
    pf.append(c_array("planet_spin_data", allf))
    pf.append("#endif")
    open(os.path.join(HERE, "..", "planet_spin_data.h"), "w").write("\n".join(pf) + "\n")
    print("planet spin: %d frames x 6 types" % PLANET_FRAMES)
    spx, W, H = saturn_pixels()
    out.append(c_array("saturn_tiles", to_tiles(spx, W, H)))
    # rotation frames: only the tiles that ever change are stored
    frames = [to_tiles(saturn_pixels(2 * math.pi * k / SPIN_FRAMES)[0], W, H) for k in range(SPIN_FRAMES)]
    changing = [i for i in range(len(frames[0])) if any(fr[i] != frames[0][i] for fr in frames)]
    sp = ["/* GENERATED by tools/gen_art.py - Saturn rotation frames (title screen) */",
          "#ifndef SATURN_SPIN_DATA_H", "#define SATURN_SPIN_DATA_H", "#include <stdint.h>", "",
          "#define SPIN_FRAMES %d" % SPIN_FRAMES, "#define SPIN_TILES %d" % len(changing),
          "static const uint8_t spin_idx[SPIN_TILES] = { " + ", ".join(str(i) for i in changing) + " };",
          c_array("spin_data", [frames[k][i] for k in range(SPIN_FRAMES) for i in changing]).replace("spin_data[", "spin_data[", 1),
          "", "#endif"]
    open(os.path.join(HERE, "..", "saturn_spin_data.h"), "w").write("\n".join(sp) + "\n")
    print("saturn spin: %d frames x %d tiles" % (SPIN_FRAMES, len(changing)))
    out.append("")
    out.append("#endif")
    previews.append((spx, W, H, [SPACE] + SATURN_PAL))
    with open(os.path.join(HERE, "..", "art_data.h"), "w") as f:
        f.write("\n".join(out) + "\n")

    # preview image: planets in a row (x3), Saturn below
    S = 3
    total_w = max(32 * 6 * S + 5 * 6, 72 * S)
    total_h = 32 * S + 8 + 64 * S
    img = [bytearray(rgb8((4, 4, 6)) * total_w) for _ in range(total_h)]
    xo = 0
    for k, (px, w, h, pal) in enumerate(previews[:6]):
        for y in range(h):
            for x in range(w):
                col = rgb8(pal[px[y][x]])
                for dy in range(S):
                    for dx in range(S):
                        o = (xo + x * S + dx) * 3
                        img[y * S + dy][o:o + 3] = bytes(col)
        xo += w * S + 6
    px, w, h, pal = previews[6]
    for y in range(h):
        for x in range(w):
            col = rgb8(pal[px[y][x]])
            for dy in range(S):
                for dx in range(S):
                    o = (x * S + dx) * 3
                    img[32 * S + 8 + y * S + dy][o:o + 3] = bytes(col)
    write_png(os.path.join(HERE, "art_preview.png"), total_w, total_h, img)
    print("wrote art_data.h and tools/art_preview.png")


main()
