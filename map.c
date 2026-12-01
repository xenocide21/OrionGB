#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"

/*
 * Galaxy maps. Each has 16, 24, 32 or 48 systems on a WORLD_W x WORLD_H grid:
 *   LATTICE  bands of four stars (at 24 systems the hand-placed original)
 *   SPIRAL   two arms winding out from a dense core
 *   RANDOM   scattered from the game's seed (a new galaxy every game)
 * map_build() is called when a game starts and again after loading a save; the same
 * (map, seed) always gives the same galaxy.
 */

static const uint8_t lat_x[LAT_SYSTEMS] = { 0, 8, 13, 17, 0, 7, 11, 17, 3, 6, 12, 16, 2, 8, 13, 18, 1, 5, 13, 18, 0, 7, 12, 18 };
static const uint8_t lat_y[LAT_SYSTEMS] = { 2, 0, 0, 2, 6, 5, 5, 6, 11, 9, 10, 11, 15, 15, 15, 14, 19, 20, 20, 18, 23, 23, 25, 24 };

/* cos(2*pi*i/32) x 64; sin(i) = cos(i - 8) */
static const int8_t cos32[32] = {
    64, 63, 59, 53, 45, 36, 24, 12, 0, -12, -24, -36, -45, -53, -59, -63,
    -64, -63, -59, -53, -45, -36, -24, -12, 0, 12, 24, 36, 45, 53, 59, 63
};

static const uint8_t mineral_cut[3][3] = {      /* cumulative %: poor, normal, rich (the rest is ultra rich) */
    { 30, 78, 98 },      /* RICH_LOW  */
    { 25, 70, 92 },      /* RICH_NORMAL */
    { 15, 52, 77 }       /* RICH_HIGH */
};

static const uint8_t size_w[NUM_SIZES] = { 16, 20, 24, 28, 14 };      /* about 23 tiles per star at every size */
static const uint8_t size_h[NUM_SIZES] = { 24, 28, 32, 40, 20 };

/* the original lattice rows, reused (scaled) for the other galaxy sizes: x per star, y offset within the band */
static const uint8_t row_x[6][4] = { { 0, 8, 13, 17 }, { 0, 7, 11, 17 }, { 3, 6, 12, 16 }, { 2, 8, 13, 18 }, { 1, 5, 13, 18 }, { 0, 7, 12, 18 } };
static const uint8_t row_o[6][4] = { { 2, 0, 0, 2 }, { 1, 0, 0, 1 }, { 2, 0, 1, 2 }, { 1, 1, 1, 0 }, { 1, 2, 2, 0 }, { 0, 0, 2, 1 } };

static uint16_t rs;

static uint8_t rnd(uint8_t n)
{
    rs = (uint16_t)(rs * 25173u + 13849u);
    return (uint8_t)(((uint16_t)(rs >> 8) * n) >> 8);
}

static uint8_t homes[NUM_RACES];

static uint8_t taken(uint8_t i, uint8_t x, uint8_t y)
{
    uint8_t j;
    for (j = 0; j < i; j++) if (sys_x[j] == x && sys_y[j] == y) return 1;
    return 0;
}

static void gen_lattice(void)
{
    uint8_t i, b, k, bands = (uint8_t)(g.nsys / 4);
    uint16_t x, y;
    if (g.nsys == LAT_SYSTEMS) {
        for (i = 0; i < LAT_SYSTEMS; i++) { sys_x[i] = lat_x[i]; sys_y[i] = lat_y[i]; }
        return;
    }
    for (i = 0, b = 0; b < bands; b++) {
        uint8_t base = (uint8_t)((uint16_t)b * (world_h - 5) / (bands - 1));
        for (k = 0; k < 4; k++, i++) {
            x = (uint16_t)row_x[b % 6][k] * (world_w - 2) / 18;
            y = (uint16_t)(base + row_o[b % 6][k]);
            while (taken(i, (uint8_t)x, (uint8_t)y)) { y++; if (y >= world_h) { y = 0; x = (x + 1) % world_w; } }
            sys_x[i] = (uint8_t)x;
            sys_y[i] = (uint8_t)y;
        }
    }
}

static void gen_spiral(void)
{
    uint8_t i, a, k, ang, rr, m = (uint8_t)(g.nsys / 2), hh = (uint8_t)(world_h / 2), hw = (uint8_t)(world_w / 2);
    int16_t x, y;
    for (i = 0; i < g.nsys; i++) {
        a = (uint8_t)(i / m);
        k = (uint8_t)(i % m);
        ang = (uint8_t)((a * 16 + (uint16_t)k * 22 / (m - 1)) & 31);
        rr = (uint8_t)(3 + (uint16_t)k * (hh - 3) / (m - 1));
        x = (int16_t)(hw + ((int16_t)cos32[ang] * rr * (hw - 1)) / (int16_t)((int16_t)hh * 64));
        y = (int16_t)(hh + ((int16_t)cos32[(ang + 24) & 31] * rr) / 64);
        if (x < 0) x = 0;
        if (x >= world_w) x = (int16_t)(world_w - 1);
        if (y < 0) y = 0;
        if (y >= world_h) y = (int16_t)(world_h - 1);
        while (taken(i, (uint8_t)x, (uint8_t)y)) {          /* nudge off a neighbour */
            y++;
            if (y >= world_h) { y = 0; x = (x + 1) % world_w; }
        }
        sys_x[i] = (uint8_t)x;
        sys_y[i] = (uint8_t)y;
    }
}

static void gen_random(void)
{
    uint8_t i, j, tries, sep = 4, x, y, ok;
    for (i = 0; i < g.nsys; i++) {
        for (tries = 0;; tries++) {
            x = rnd(world_w);
            y = rnd(world_h);
            ok = 1;
            for (j = 0; j < i; j++) {
                int8_t dx = (int8_t)x - (int8_t)sys_x[j], dy = (int8_t)y - (int8_t)sys_y[j];
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                if (dx < sep && dy < sep) { ok = 0; break; }
            }
            if (ok) break;
            if (tries == 60) { sep = (uint8_t)(sep > 1 ? sep - 1 : 1); tries = 0; }
        }
        sys_x[i] = x;
        sys_y[i] = y;
    }
}

static uint8_t dist2(uint8_t a, uint8_t b) { return sys_dist(a, b); }

static void pick_homes(void)
{
    uint8_t i, k = 1, best, bd, md, d, n;
    if (g.map == MAP_LATTICE) {                         /* the original start positions */
        n = (uint8_t)(g.nsys / 4);                      /* the four corners of the lattice */
        homes[0] = (uint8_t)((n - 1) * 4); homes[1] = 3; homes[2] = 0; homes[3] = (uint8_t)(n * 4 - 1);
        k = 4;
    } else {                                              /* the system farthest from the centre */
        bd = 0;
        homes[0] = 0;
        for (i = 0; i < g.nsys; i++) {
            int8_t dx = (int8_t)sys_x[i] - (int8_t)(world_w / 2), dy = (int8_t)sys_y[i] - (int8_t)(world_h / 2);
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            d = (uint8_t)(dx > dy ? dx + dy / 2 : dy + dx / 2);
            if (d > bd) { bd = d; homes[0] = i; }
        }
    }
    for (; k < NUM_RACES; k++) {                        /* each next home is as far as possible from the others */
        best = 0;
        bd = 0;
        for (i = 0; i < g.nsys; i++) {
            md = 255;
            for (n = 0; n < k; n++) {
                if (homes[n] == i) { md = 0; break; }
                d = dist2(i, homes[n]);
                if (d < md) md = d;
            }
            if (md > bd) { bd = md; best = i; }
        }
        homes[k] = best;
    }
}

static void names(void)
{
    uint8_t i, j, t, p;
    const char *s;
    const char *sol = sys_name_base[20];
    for (i = 0; i < MAX_SYSTEMS; i++) sys_name[i] = sys_name_base[i];
    if (g.map != MAP_LATTICE) {                         /* shuffle the whole name list for the other maps */
        rs = (uint16_t)(g.seed ^ 0x5A5A);
        for (i = MAX_SYSTEMS - 1; i > 0; i--) {
            j = rnd((uint8_t)(i + 1));
            s = sys_name[i]; sys_name[i] = sys_name[j]; sys_name[j] = s;
        }
    }
    p = homes[0];                                       /* the player always starts at SOL */
    for (t = 0; t < g.nsys; t++) if (sys_name[t] == sol) break;
    if (t < g.nsys) { s = sys_name[p]; sys_name[p] = sys_name[t]; sys_name[t] = s; }
    else sys_name[p] = sol;
}

void map_build(void) BANKED
{
    world_w = size_w[g.size];
    world_h = size_h[g.size];
    if (g.map == MAP_LATTICE) {
        gen_lattice();
    } else if (g.map == MAP_SPIRAL) {
        gen_spiral();
    } else {
        rs = g.seed;
        gen_random();
    }
    pick_homes();
    names();
}

uint8_t map_home(uint8_t k) BANKED { return homes[k]; }

/* Planet type, size and mineral wealth. The lattice keeps its hand-made planets (and mineral table)
 * unless the ultra-rich setting is changed. */
static const uint8_t type_lo[NUM_PTYPES]   = { 90, 70, 50, 40, 40, 40 };
static const uint8_t type_span[NUM_PTYPES] = { 4, 5, 5, 4, 9, 4 };       /* sizes lo, lo+10 ... in steps of 10 */

void map_fill_planets(void) BANKED
{
    uint8_t i, r, c, t;
    rs = (uint16_t)(g.seed * 31u + 7u);
    for (i = 0; i < NUM_SYSTEMS; i++) {
        Planet *p = &g.planets[i];
        if (g.map == MAP_LATTICE && g.nsys == LAT_SYSTEMS) {
            p->type = sys_ptype[i];
            p->max_pop = sys_maxpop[i];
        } else {
            r = rnd(100);
            t = (r < 15) ? PT_TERRAN : (r < 30) ? PT_OCEAN : (r < 50) ? PT_DESERT :
                (r < 65) ? PT_ICE : (r < 85) ? PT_BARREN : PT_LAVA;
            p->type = t;
            p->max_pop = (uint16_t)(type_lo[t] + 10 * rnd(type_span[t]));
        }
        r = rnd(100);
        c = (r < mineral_cut[g.rich][0]) ? 0 : (r < mineral_cut[g.rich][1]) ? 1 : (r < mineral_cut[g.rich][2]) ? 2 : 3;
        p->mineral = (g.map == MAP_LATTICE && g.nsys == LAT_SYSTEMS && g.rich == RICH_NORMAL) ? sys_mineral[i] : c;
    }
    for (i = 0; i < 4; i++) g.planets[homes[i]].mineral = 1;      /* home worlds are all NORMAL */
}
