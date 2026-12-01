#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "art.h"

/* Planet ("zoom") screen: illustration, stats, and the current production item.
 * A opens the build list (scr_build.c) for planets you own. */

static const uint8_t cls_pal[4] = { PAL_DIM, PAL_GREEN, PAL_BLUE, PAL_RED };

static uint8_t mine;

/* append "label value" style text */
static char *put_u(char *d, uint16_t v) { return fmt_u(d, v); }

static void draw_stats(void)
{
    Planet *p = &g.planets[g.sel];
    char b[24];
    char *e;

    strcpy(b, "POP ");
    e = fmt_tenths(b + 4, p->pop);
    *e++ = '/';
    fmt_tenths(e, pop_cap(g.sel));
    text_w(6, 3, b, 14, PAL_UI);

    if (p->owner == NO_OWNER) {
        text_w(6, 4, "PROD -", 14, PAL_DIM);
        text_w(6, 5, "FACT -", 14, PAL_DIM);
        text_w(1, 6, "NO COLONY HERE.", 19, PAL_DIM);
        return;
    }
    strcpy(b, "PROD ");
    e = fmt_tenths(b + 5, planet_prod(g.sel));
    strcpy(e, " PP");
    text_w(6, 4, b, 14, PAL_UI);

    strcpy(b, "FACT ");
    e = put_u(b + 5, p->fact);
    *e++ = '/';
    put_u(e, fact_max(g.sel));
    text_w(6, 5, b, 14, PAL_UI);

    strcpy(b, mineral_name[p->mineral]);
    strcat(b, " MINERALS");
    text_w(1, 6, b, 19, PAL_DIM);
}

static void draw_build(void)
{
    Planet *p = &g.planets[g.sel];
    char b[24];
    char nm[16];
    char *e;
    uint8_t pct[NUM_SL], i, st = planet_food(g.sel, 0);
    static const char *const food_txt[4] = { "FOOD OK", "FOOD: ECO BAR", "FOOD IMPORTED", "STARVING!" };
    static const uint8_t food_pal[4] = { PAL_GREEN, PAL_GREEN, PAL_BLUE, PAL_RED };

    planet_alloc(g.sel, pct);
    text(1, 8, food_txt[st], food_pal[st]);
    if (p->flags & PF_WASTE) text(14, 8, "WASTE!", PAL_GOLD);

    {   /* colour-coded production split: numbers on row 9, stacked bar on row 14 */
        uint8_t x = 1, t, cum = 0, prev = 0;
        uint8_t row[18];
        text_w(1, 9, "", 19, PAL_UI);
        for (i = 0; i < NUM_SL; i++) {
            e = b;
            *e++ = sl_name[i][0];
            e = put_u(e, pct[i]);
            *e = 0;
            text(x, 9, b, sl_pal[i]);
            x += (uint8_t)strlen(b) + 1;
            cum += pct[i];
            t = (uint8_t)(((uint16_t)cum * 18 + 50) / 100);
            if (i == NUM_SL - 1) t = 18;
            while (prev < t) { row[prev] = T_BAR0 + 8; set_pal(1 + prev, 14, 1, 1, sl_pal[i]); prev++; }
        }
        set_bkg_tiles(1, 14, 18, 1, row);
    }

    if (mod_on(g.sel, MOD_SHIPYARD)) {
        uint8_t eta = ship_eta(g.sel);
        design_name(p->owner, p->ship, b);
        if (eta) { strcat(b, " IN "); e = put_u(b + strlen(b), eta); strcpy(e, "T"); }
        else if (!ship_unlocked(p->owner, p->ship)) strcat(b, " LOCKED");
        text_w(1, 10, b, 19, PAL_UI);
    } else {
        text_w(1, 10, "NO SHIPYARD", 19, PAL_DIM);
    }

    strcpy(b, "RESERVE ");
    e = put_u(b + 8, (uint16_t)(p->reserve / 10));
    strcpy(e, "  BASES ");
    put_u(e + 8, p->bases);
    text_w(1, 11, b, 19, PAL_UI);

    if (p->mod_build != NO_MOD) {
        uint16_t c = mod_cost(p->mod_build);
        mod_info(p->mod_build, nm, 0, 0, 0, 0);
        strcpy(b, "BUILDING ");
        strcat(b, nm);
        text_w(1, 12, b, 19, PAL_GOLD);
        e = put_u(b, (uint16_t)(((uint32_t)p->mprog * 100) / c));
        strcpy(e, "%");
        text_rw(15, 13, b, 4, PAL_GOLD);
    } else {
        uint8_t m, n = 0;
        for (m = 0; m < NUM_MODS; m++) if ((p->mods >> m) & 1) n++;
        strcpy(b, "MODULES ");
        put_u(b + 8, n);
        text_w(1, 12, b, 19, PAL_DIM);
        text_w(15, 13, "", 4, PAL_UI);
    }
    if (p->reloc != NO_DEST) {
        strcpy(b, "RELOC ");
        strncat(b, sys_name[p->reloc], 12);
        text_w(1, 13, b, 14, PAL_BLUE);
    } else {
        text_w(1, 13, "", 14, PAL_UI);
    }
}

static void draw_fleet_here(void)
{
    char b[24], nm[12];
    uint8_t n[NUM_SHIPS];
    uint8_t i, t, k = 0, shown = 0;

    for (t = 0; t < NUM_SHIPS; t++) n[t] = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != g.player || f->loc != g.sel || f->dest != NO_DEST) continue;
        for (t = 0; t < NUM_SHIPS; t++) n[t] = (uint8_t)(n[t] + f->n[t]);
    }
    for (t = 0; t < NUM_SHIPS; t++) {
        if (!n[t]) continue;
        if (shown == 4) { b[k++] = '.'; b[k++] = '.'; break; }
        k = (uint8_t)(fmt_u(b + k, n[t]) - b);
        design_name(g.player, t, nm);
        nm[3] = 0;
        strcpy(b + k, nm);
        k = (uint8_t)(k + strlen(nm));
        b[k++] = ' ';
        shown++;
    }
    b[k] = 0;
    text(1, 15, "FLEET HERE", PAL_GOLD);
    text_w(1, 16, b, 19, PAL_UI);
}


/* Foreign fleets at this system are never "docked": they circle the planet in orbit, so they are always visible.
 * Shown where you own the planet or have ships there. One sprite per fleet, tinted by relation. */
static const int8_t orb_x[16] = { 0, 7, 12, 16, 17, 16, 12, 7, 0, -7, -12, -16, -17, -16, -12, -7 };
static const int8_t orb_y[16] = { -19, -18, -13, -7, 0, 7, 13, 18, 19, 18, 13, 7, 0, -7, -13, -18 };
static uint8_t orb_n, orb_fleet[6], orb_tick;

static void orbit_init(void)
{
    uint8_t i, seen = mine;
    orb_n = 0;
    for (i = 0; i < MAX_FLEETS && !seen; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == g.player && f->loc == g.sel && f->dest == NO_DEST) seen = 1;
    }
    if (!seen) return;
    for (i = 0; i < MAX_FLEETS && orb_n < 6; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == NO_OWNER || f->owner == g.player || f->loc != g.sel || f->dest != NO_DEST) continue;
        orb_fleet[orb_n++] = i;
    }
}

static void orbit_draw(void)
{
    uint8_t k, t, a, best;
    for (k = 0; k < 6; k++) {
        Fleet *f;
        if (k >= orb_n) { spr_hide((uint8_t)(1 + k)); continue; }
        f = &g.fleets[orb_fleet[k]];
        best = 0;
        for (t = 1; t < 3; t++) if (f->n[t] > f->n[best]) best = t;
        a = (uint8_t)((orb_tick / 6 + k * 5) & 15);
        spr_put((uint8_t)(1 + k), (uint8_t)(24 - 4 + orb_x[a]), (uint8_t)(30 - 4 + orb_y[a]),
                (uint8_t)(ST_FIGHTER + best), (uint8_t)((race_class(f->owner) + 1) | ((a >= 8) ? S_FLIP : 0)));
    }
}

void planet_enter(void) BANKED
{
    Planet *p = &g.planets[g.sel];
    uint8_t cls = sys_class(g.sel);

    mine = (p->owner == g.player);

    header(sys_name[g.sel], g.turn);
    art_planet(1, 2, p->type, PAL_BLUE);
    planet_spin_reset();
    if (p->owner == NO_OWNER) text(6, 2, "UNOWNED", PAL_DIM);
    else                      text(6, 2, race_info[p->owner].name, cls_pal[cls]);

    hline(0, 7, SCREEN_W);
    draw_stats();
    if (mine) {
        draw_build();
        draw_fleet_here();
        footer("A:BARS SEL:MODS");
    } else {
        text(1, 8, ptype_name[p->type], PAL_GOLD);
        text(1, 9, "WORLD", PAL_GOLD);
        footer("B:BACK");
    }
    orb_tick = 0;
    orbit_init();
    orbit_draw();
}

uint8_t planet_update(uint8_t keys, uint8_t pressed) BANKED
{
    (void)keys;
    planet_spin_tick(g.planets[g.sel].type);
    if (orb_n) { orb_tick++; orbit_draw(); }
    if (pressed & J_B) {
        uint8_t r = back_to;
        back_to = SCR_GALAXY;
        return r;
    }
    if (mine && (pressed & J_A)) return SCR_BUILD;
    if (mine && (pressed & J_SELECT)) return SCR_MODS;
    return SCR_STAY;
}
