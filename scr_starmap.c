#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * STAR MAP: the whole galaxy on one screen.  Known stars are drawn in their owner's race colour
 * (letters on the plain Game Boy), unexplored stars stay '?'.  The cursor jumps from star to star;
 * A opens a small info window for the star under it.
 */

#define MX0 0
#define MY0 1
#define MW  20
#define MH  16
#define PW  13          /* popup size */
#define PH  9

static uint8_t mx[48], my[48];                 /* screen tile of every system */
static uint8_t occ[MH][MW / 8 + 1];            /* occupied tiles (bit grid) */
static uint8_t slot_race[4];                   /* race id owning BG palette 2..5 on this screen */
static uint8_t popup, tick;
static uint8_t cx, cy, over;               /* free cursor (screen tile) and the star under it (or NO_SYS) */

#define OCC(x, y)     (occ[y][(x) >> 3] & (1 << ((x) & 7)))
#define OCC_SET(x, y) (occ[y][(x) >> 3] |= (uint8_t)(1 << ((x) & 7)))

/* Map colour per race: Terran blue, Cogwright teal, Sskar green, Ursari tan, Panthari rose, Corvari coral. */
static const uint16_t race_ink[6] = {
    RGB(10, 22, 31), RGB(10, 28, 26), RGB( 8, 28,  8), RGB(27, 17,  8), RGB(31, 12, 22), RGB(31, 14, 10)
};
#ifndef GBC_BUILD
static const char race_letter[6] = { 'T', 'C', 'S', 'U', 'P', 'V' };
#endif

static uint8_t race_pal(uint8_t r)
{
    uint8_t i;
    for (i = 0; i < 4; i++) if (slot_race[i] == r) return (uint8_t)(2 + i);
    return PAL_DIM;
}

/* The palette for each race in this galaxy, assigned from the stars the player has seen. */
static void assign_palettes(void)
{
    uint8_t i, n = 0, k;
    uint16_t c[4];
    memset(slot_race, 0xFF, sizeof slot_race);
    slot_race[0] = g.player;                         /* always first */
    n = 1;
    for (i = 0; i < NUM_SYSTEMS; i++) {
        uint8_t o = g.planets[i].owner;
        if (o == NO_OWNER || !EXPLORED(i)) continue;
        for (k = 0; k < n; k++) if (slot_race[k] == o) break;
        if (k == n && n < 4) slot_race[n++] = o;
    }
    for (i = 0; i < n; i++) {
        c[3] = race_ink[slot_race[i] < 6 ? slot_race[i] : 0];
        pal_ink((uint8_t)(2 + i), c[3]);
        { uint8_t r = (uint8_t)(c[3] & 31), gg = (uint8_t)((c[3] >> 5) & 31), bb = (uint8_t)((c[3] >> 10) & 31);
            c[0] = 0; c[1] = c[3]; c[2] = c[3];                              /* OBJ: colour 0 is transparent */
            c[3] = RGB(r + (31 - r) * 2 / 3, gg + (31 - gg) * 2 / 3, bb + (31 - bb) * 2 / 3); }   /* ship highlight = a paler tint */
        spr_pal_load((uint8_t)(4 + i), c);
    }
    /* rich unowned worlds (colonisation targets) glow gold: BG palette 6 is unused on this screen */
    pal_ink(6, RGB(31, 27, 6));
}

/* Scale the world onto the screen; two stars never share a tile. */
static void place_stars(void)
{
    uint8_t i, d, dx, dy, x, y, ok;
    memset(occ, 0, sizeof occ);
    for (i = 0; i < NUM_SYSTEMS; i++) {
        int8_t bx = (int8_t)((uint16_t)sys_x[i] * (MW - 1) / (WORLD_W - 1));
        int8_t by = (int8_t)((uint16_t)sys_y[i] * (MH - 1) / (WORLD_H - 1));
        ok = 0;
        for (d = 0; d < 4 && !ok; d++) {
            for (dy = 0; dy <= (uint8_t)(2 * d) && !ok; dy++) {
                for (dx = 0; dx <= (uint8_t)(2 * d) && !ok; dx++) {
                    int8_t ax = (int8_t)(bx + (int8_t)dx - (int8_t)d);
                    int8_t ay = (int8_t)(by + (int8_t)dy - (int8_t)d);
                    if (ax < 0 || ay < 0 || ax >= MW || ay >= MH) continue;
                    x = (uint8_t)ax; y = (uint8_t)ay;
                    if (OCC(x, y)) continue;
                    OCC_SET(x, y);
                    mx[i] = (uint8_t)(MX0 + x);
                    my[i] = (uint8_t)(MY0 + y);
                    ok = 1;
                }
            }
        }
        if (!ok) { mx[i] = (uint8_t)(MX0 + bx); my[i] = (uint8_t)(MY0 + by); }   /* cannot happen at these sizes */
    }
}

static void draw_star(uint8_t i)
{
    uint8_t o = g.planets[i].owner;
    if (!EXPLORED(i)) { put_tile(mx[i], my[i], '?' - 32, PAL_DIM); return; }
    if (o == NO_OWNER) {
        if (g.planets[i].mineral >= 2) put_tile(mx[i], my[i], T_STAR_M, PAL_HILITE);   /* rich: bigger, and gold on Game Boy Color */
        else                           put_tile(mx[i], my[i], T_STAR_S, PAL_DIM);
        return;
    }
#ifdef GBC_BUILD
    put_tile(mx[i], my[i], (uint8_t)(o == g.player ? T_STAR_L : T_STAR_M), race_pal(o));
#else
    put_tile(mx[i], my[i], (uint8_t)(race_letter[o < 6 ? o : 0] - 32), o == g.player ? PAL_GOLD : PAL_UI);
#endif
}

static void draw_map(void)
{
    uint8_t i;
    fill(MX0, MY0, MW, MH, T_BLANK, PAL_UI);
    for (i = 0; i < NUM_SYSTEMS; i++) draw_star(i);
}

static void stat(uint8_t x, uint8_t y, const char *label, const char *val)
{
    text_w((uint8_t)(x + 1), y, label, 5, PAL_UI);
    text_rw((uint8_t)(x + 6), y, val, 6, PAL_UI);
}

/* Travel distance (tiles) from a system to the nearest planet the player owns; 255 if none. */
static uint8_t nearest_own(uint8_t i)
{
    uint8_t j, d, best = 255;
    for (j = 0; j < NUM_SYSTEMS; j++) {
        if (j == i || g.planets[j].owner != g.player) continue;
        d = sys_dist(i, j);
        if (d < best) best = d;
    }
    return best;
}

static void ships_draw(void)
{
    uint8_t i, k, slot = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        int16_t x, y, tot, done;
        if (popup || f->owner == NO_OWNER || f->dest == NO_DEST) continue;
        if (f->owner != g.player && !(EXPLORED(f->loc) && EXPLORED(f->dest))) continue;
        tot = fleet_trip(i);
        done = (int16_t)(2 * (tot - f->eta) + 1);
        if (done < 1) done = 1;
        x = (int16_t)(mx[f->loc] * 8 + ((int16_t)mx[f->dest] - mx[f->loc]) * 8 * done / (2 * tot));
        y = (int16_t)(my[f->loc] * 8 + ((int16_t)my[f->dest] - my[f->loc]) * 8 * done / (2 * tot));
        if (slot >= MAX_SHIP_SPR) break;
        for (k = 0; k < 4; k++) if (slot_race[k] == f->owner) break;
        ship_show(slot++, (uint8_t)x, (uint8_t)y, (uint8_t)(k < 4 ? 4 + k : 1), (uint8_t)((tick >> 4) & 1));
    }
    while (slot < MAX_SHIP_SPR) ship_hide(slot++);
}

static void show_popup(void)
{
    uint8_t i = g.sel, y0, x0, o, d;
    if (over == NO_SYS) return;
    Planet *p = &g.planets[i];
    char b[12];

    y0 = (my[i] < 8) ? 8 : 1;                       /* open on the side away from the cursor */
    x0 = (mx[i] >= 13) ? 0 : 7;
    fill(x0, y0, PW, PH, T_BLANK, PAL_UI);
    hline((uint8_t)(x0 + 1), y0, PW - 2);
    hline((uint8_t)(x0 + 1), (uint8_t)(y0 + PH - 1), PW - 2);
    vline(x0, (uint8_t)(y0 + 1), PH - 2);
    vline((uint8_t)(x0 + PW - 1), (uint8_t)(y0 + 1), PH - 2);
    put_tile(x0, y0, T_CORNER_TL, PAL_UI);
    put_tile((uint8_t)(x0 + PW - 1), y0, T_CORNER_TR, PAL_UI);
    put_tile(x0, (uint8_t)(y0 + PH - 1), T_CORNER_BL, PAL_UI);
    put_tile((uint8_t)(x0 + PW - 1), (uint8_t)(y0 + PH - 1), T_CORNER_BR, PAL_UI);

    if (!EXPLORED(i)) {
        text((uint8_t)(x0 + 2), (uint8_t)(y0 + 2), "UNKNOWN", PAL_DIM);
        text((uint8_t)(x0 + 2), (uint8_t)(y0 + 3), "NOT SEEN", PAL_DIM);
    } else {
        o = p->owner;
        text((uint8_t)(x0 + 2), (uint8_t)(y0 + 1), sys_name[i], PAL_GOLD);
        if (o == NO_OWNER) text((uint8_t)(x0 + 2), (uint8_t)(y0 + 2), "UNOWNED", PAL_DIM);
        else               text((uint8_t)(x0 + 2), (uint8_t)(y0 + 2), race_info[o].name, race_pal(o));
        text((uint8_t)(x0 + 2), (uint8_t)(y0 + 3), ptype_name[p->type], PAL_DIM);
        fmt_tenths(b, p->pop);
        stat(x0, (uint8_t)(y0 + 4), "POP", b);
        fmt_u(b, p->bases);
        stat(x0, (uint8_t)(y0 + 5), "BASES", b);
        fmt_u(b, ships_at(i));
        stat(x0, (uint8_t)(y0 + 6), "SHIPS", b);
        d = (o == g.player) ? 255 : nearest_own(i);
        if (d == 255) strcpy(b, "-"); else fmt_u(b, d);
        stat(x0, (uint8_t)(y0 + 7), "DIST", b);
    }
    popup = 1;
    ships_draw();
    footer("A/B:CLOSE");
}

static void close_popup(void)
{
    popup = 0;
    draw_map();
    cursor_show(cx, cy);
    ships_draw();
    footer("+:MOVE A:INFO B:BACK");
}

static void move_selection(uint8_t dir)
{
    uint8_t i, pass, best = NO_SYS;
    int8_t cx = (int8_t)mx[g.sel], cy = (int8_t)my[g.sel];
    int16_t best_score = 32000;
    static const uint8_t lim[3] = { 2, 4, 100 };

    for (pass = 0; pass < 3 && best == NO_SYS; pass++) {
        for (i = 0; i < NUM_SYSTEMS; i++) {
            int8_t dx, dy, prim, orth;
            int16_t score;
            if (i == g.sel) continue;
            dx = (int8_t)mx[i] - cx;
            dy = (int8_t)my[i] - cy;
            switch (dir) {
            case J_UP:    prim = -dy; orth = dx; break;
            case J_DOWN:  prim = dy;  orth = dx; break;
            case J_LEFT:  prim = -dx; orth = dy; break;
            default:      prim = dx;  orth = dy; break;
            }
            if (orth < 0) orth = -orth;
            if (prim <= 0 || orth > prim * lim[pass]) continue;
            score = prim + orth * 2;
            if (score < best_score) { best_score = score; best = i; }
        }
    }
    if (best != NO_SYS) {
        g.sel = best;
        cx = mx[best]; cy = my[best]; over = best;
        cursor_show(cx, cy);
    }
}

/* Free cursor over the whole map area, one tile per step in any of 8 directions. */
static void move_cursor(uint8_t m)
{
    uint8_t i, nx = cx, ny = cy;
    if ((m & J_LEFT)  && nx > MX0)            nx--;
    if ((m & J_RIGHT) && nx < MX0 + MW - 1)   nx++;
    if ((m & J_UP)    && ny > MY0)            ny--;
    if ((m & J_DOWN)  && ny < MY0 + MH - 1)   ny++;
    if (nx == cx && ny == cy) return;
    cx = nx; cy = ny;
    over = NO_SYS;
    for (i = 0; i < NUM_SYSTEMS; i++) if (mx[i] == nx && my[i] == ny) { over = i; g.sel = i; break; }
    cursor_show(cx, cy);
}

void starmap_enter(void) BANKED
{
    popup = 0;
    header("STAR MAP", g.turn);
    assign_palettes();
    place_stars();
    draw_map();
    cx = mx[g.sel]; cy = my[g.sel]; over = g.sel;
    dpad_reset();
    cursor_show(cx, cy);
    tick = 0;
    ships_draw();
    footer("+:MOVE A:INFO B:BACK");
}

uint8_t starmap_update(uint8_t keys, uint8_t pressed) BANKED
{
    if (popup) {
        if (pressed & (J_A | J_B)) close_popup();
        return SCR_STAY;
    }
    if ((++tick & 15) == 0) ships_draw();
    if (demo_on) {                                   /* the attract demo is recorded for snapping */
        if (pressed & J_UP)    move_selection(J_UP);
        if (pressed & J_DOWN)  move_selection(J_DOWN);
        if (pressed & J_LEFT)  move_selection(J_LEFT);
        if (pressed & J_RIGHT) move_selection(J_RIGHT);
    } else {
        uint8_t st = dpad_step(keys);
        if (st) move_cursor(st);
    }
    if (pressed & J_A) show_popup();
    if (pressed & (J_B | J_SELECT)) { uint8_t k; cursor_hide(); for (k = 0; k < MAX_SHIP_SPR; k++) ship_hide(k); spr_pal_reset(); return SCR_GALAXY; }
    return SCR_STAY;
}
