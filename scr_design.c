#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* Ship design screen (v1.2): ten design slots, each a hull plus modules unlocked by technology.
 * Rows: 0 = slot, 1 = hull, 2 = name, 3.. = module slots of the hull.
 * A design whose ships exist cannot be changed until they are gone. */

#define R_SLOT 0
#define R_HULL 1
#define R_NAME 2
#define R_MOD  3
#define Y0     2
#define NCH    37

static const uint8_t slot_icons[5 * 16] = {
    /* WPN */ 0x00, 0x00, 0x18, 0x18, 0x3C, 0x3C, 0x24, 0x3C, 0x24, 0x3C, 0x66, 0x7E, 0x66, 0x66, 0x00, 0x00,
    /* ENG */ 0x10, 0x10, 0x30, 0x30, 0x38, 0x38, 0x6C, 0x7C, 0x44, 0x7C, 0x44, 0x7C, 0x38, 0x38, 0x00, 0x00,
    /* PWR */ 0x0C, 0x0C, 0x18, 0x18, 0x30, 0x30, 0x7C, 0x7C, 0x18, 0x18, 0x30, 0x30, 0x60, 0x60, 0x00, 0x00,
    /* DEF */ 0x7E, 0x7E, 0x42, 0x7E, 0x42, 0x7E, 0x42, 0x7E, 0x24, 0x3C, 0x18, 0x18, 0x00, 0x00, 0x00, 0x00,
    /* ACC */ 0x18, 0x18, 0x7E, 0x7E, 0xE7, 0xFF, 0xC3, 0xFF, 0xE7, 0xFF, 0x7E, 0x7E, 0x18, 0x18, 0x00, 0x00,
};

/* icon index and colour for a module slot type: W weapon, E engine, P power, D defence, anything else accessory */
static uint8_t icon_of(char c) { return c == 'W' ? 0 : c == 'E' ? 1 : c == 'P' ? 2 : c == 'D' ? 3 : 4; }
static const uint8_t icon_pal[5] = { PAL_RED, PAL_GOLD, PAL_BLUE, PAL_GREEN, PAL_DIM };

static const char chars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
static uint8_t slot, row, editing, cpos;
static char ebuf[9];
static char msg[21];

static void say(const char *s);
static Design *cur(void) { return &g.pdes[slot]; }

static uint8_t nrows(void)
{
    Design *d = cur();
    return (uint8_t)(R_MOD + (d->hull == HULL_NONE ? 0 : hull_slots(d->hull)));
}

static uint8_t fleets_use(void)
{
    uint8_t i;
    for (i = 0; i < MAX_FLEETS; i++) if (g.fleets[i].owner == g.player && g.fleets[i].n[slot]) return 1;
    return 0;
}

static uint8_t planets_use(void)
{
    uint8_t i;
    for (i = 0; i < NUM_SYSTEMS; i++) if (g.planets[i].owner == g.player && g.planets[i].ship == slot) return 1;
    return 0;
}

static char *cat(char *e, const char *s) { while (*s) *e++ = *s++; return e; }

static void draw_row(uint8_t r)
{
    Design *d = cur();
    uint8_t y = (uint8_t)(Y0 + r), hi = (r == row), pal = hi ? PAL_HILITE : PAL_UI;
    char b[16], *e;

    if (r >= nrows()) { fill(0, y, SCREEN_W, 1, T_BLANK, PAL_UI); return; }
    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (hi) put_tile(0, y, '>' - 32, pal);
    if (r == R_SLOT) {
        text(2, y, "SLOT", pal);
        e = fmt_u(b, (uint16_t)(slot + 1));
        *e++ = '/'; e = fmt_u(e, NUM_SHIPS);
        text(8, y, b, pal);
        if (fleets_use()) text(15, y, "USED", hi ? PAL_HILITE : PAL_GOLD);
    } else if (r == R_HULL) {
        text(2, y, "HULL", pal);
        if (d->hull == HULL_NONE) text(8, y, "- NONE -", hi ? pal : PAL_DIM);
        else { hull_name(d->hull, b); text(8, y, b, pal); }
    } else if (r == R_NAME) {
        text(2, y, "NAME", pal);
        if (editing) {
            text(8, y, ebuf, PAL_GOLD);
            put_tile((uint8_t)(8 + cpos), y, (uint8_t)(ebuf[cpos] - 32), PAL_HILITE);
        } else if (d->name[0]) text(8, y, d->name, pal);
        else if (d->hull != HULL_NONE) { hull_name(d->hull, b); text(8, y, b, hi ? pal : PAL_DIM); }
    } else {
        uint8_t m = d->mod[r - R_MOD];
        {
            char c = hull_slot_type(d->hull, (uint8_t)(r - R_MOD));
            uint8_t k = icon_of(c), ip = hi ? pal : icon_pal[k];
            put_tile(2, y, (uint8_t)(T_ART + k), ip);                       /* slot-type icon, coloured by type */
            text(4, y, c == 'W' ? "WPN" : c == 'E' ? "ENG" : c == 'P' ? "PWR" : c == 'D' ? "DEF" : "ACC", ip);
        }
        if (!m) text(8, y, "EMPTY", hi ? pal : PAL_DIM);
        else { smod_name(m, b); text(8, y, b, pal); }
    }
}

static uint8_t seg(uint8_t x, uint8_t y, const char *s, uint8_t pal)
{
    text(x, y, s, pal);
    return (uint8_t)(x + strlen(s) + 1);
}

static void draw_stats(void)
{
    Design *d = cur();
    DStat s;
    char b[24], *e;
    uint16_t c;
    uint8_t x;
    fill(0, 14, SCREEN_W, 3, T_BLANK, PAL_UI);
    if (d->hull == HULL_NONE) return;
    dstat_of(g.player, d, &s);
    c = ship_cost_of(g.player, d);
    e = cat(b, "HP "); fmt_u(e, s.hp);
    x = seg(0, 14, b, PAL_GREEN);
    e = cat(b, "SPD "); fmt_u(e, s.speed ? s.speed : 1);
    x = seg(x, 14, b, PAL_BLUE);
    e = cat(b, "PP "); fmt_tenths(e, c);
    seg(x, 14, b, PAL_GOLD);
    if (!hull_armed(d->hull)) {                    /* a support ship: what it lends to its fleet */
        e = cat(b, "FLEET AMMO+"); e = fmt_u(e, s.aura_ammo);
        e = cat(e, " CHG+"); e = fmt_u(e, (uint16_t)(s.aura_chg + s.aura_rech));
        *e = 0;
        text(0, 15, b, PAL_GREEN);
        e = cat(b, "DMG+"); e = fmt_u(e, s.aura_dmg);
        e = cat(e, "%");
        *e = 0;
        x = seg(0, 16, b, PAL_RED);
        e = cat(b, "EVADE "); e = fmt_u(e, s.aura_ev);
        e = cat(e, "%");
        *e = 0;
        seg(x, 16, b, PAL_BLUE);
        return;
    }
    e = cat(b, "ATK B"); e = fmt_u(e, s.bdmg);
    e = cat(e, " E"); fmt_u(e, s.edmg);
    x = seg(0, 15, b, PAL_RED);
    e = cat(b, "UPK "); fmt_tenths(e, (uint16_t)(s.cost / 90));
    seg(x, 15, b, PAL_GOLD);
    e = cat(b, "RES B"); e = fmt_u(e, s.resB);
    e = cat(e, " E"); fmt_u(e, s.resE);
    x = seg(0, 16, b, PAL_BLUE);
    if (s.ammo) { e = cat(b, "A"); fmt_u(e, s.ammo); x = seg(x, 16, b, PAL_GREEN); }
    if (s.cap)  { e = cat(b, "C"); fmt_u(e, s.cap);  seg(x, 16, b, PAL_DIM); }
}

static void say(const char *s)
{
    strncpy(msg, s, 20); msg[20] = 0;
    text_w(0, 13, msg, 20, PAL_GOLD);
}

static void redraw(void)
{
    uint8_t r;
    for (r = 0; r < R_MOD + MAX_SLOTS; r++) draw_row(r);
    draw_stats();
}

static void set_hint(void)
{
    footer(editing ? "+:LETTER A:OK" : (row == R_NAME ? "A:NAME SEL:AUTO" : "<>:SET SEL:AUTO"));
}

void design_enter(void) BANKED
{
    header("DESIGN", g.turn);
    set_bkg_data(T_ART, 5, slot_icons);
    slot = 0; row = 0; editing = 0; msg[0] = 0;
    redraw();
    say("");
    set_hint();
}

/* next hull choice in direction dir (value NUM_HULLS = delete the slot) */
static void change_hull(int8_t dir)
{
    Design *d = cur();
    uint8_t v = (d->hull == HULL_NONE) ? NUM_HULLS : d->hull, n;
    for (n = 0; n <= NUM_HULLS; n++) {
        v = (uint8_t)((v + NUM_HULLS + 1 + dir) % (NUM_HULLS + 1));
        if (v == NUM_HULLS) { if (slot >= 6 && !planets_use()) break; }
        else if (hull_unlocked(g.player, v)) break;
    }
    if (v == d->hull || (v == NUM_HULLS && d->hull == HULL_NONE)) return;
    memset(d, 0, sizeof *d);
    d->hull = (v == NUM_HULLS) ? HULL_NONE : v;
}

static void change_mod(int8_t dir)
{
    Design *d = cur();
    uint8_t i = (uint8_t)(row - R_MOD), m = d->mod[i], n;
    uint32_t u = smods_unlocked(g.player);
    for (n = 0; n < NUM_SMODS; n++) {
        m = (uint8_t)((m + NUM_SMODS + dir) % NUM_SMODS);
        if (!m || (((u >> m) & 1) && smod_fits(d->hull, (uint8_t)(row - R_MOD), m))) break;
    }
    if (m == d->mod[i]) say("NOTHING UNLOCKED");
    d->mod[i] = m;
}

static void end_edit(void)
{
    Design *d = cur();
    uint8_t n = 8;
    while (n && ebuf[n - 1] == ' ') n--;
    memcpy(d->name, ebuf, n);
    d->name[n] = 0;
    editing = 0;
    set_hint();
}

uint8_t design_update(uint8_t keys, uint8_t pressed) BANKED
{
    Design *d = cur();
    int8_t dir = 0;
    uint8_t old = row, p;
    (void)keys;

    if (editing) {
        if (pressed & (J_A | J_B)) { end_edit(); draw_row(R_NAME); return SCR_STAY; }
        for (p = 0; p < NCH - 1 && chars[p] != ebuf[cpos]; p++) ;
        if (pressed & J_UP)   { ebuf[cpos] = chars[(p + 1) % NCH]; }
        if (pressed & J_DOWN) { ebuf[cpos] = chars[(p + NCH - 1) % NCH]; }
        if (pressed & J_RIGHT) cpos = (uint8_t)((cpos + 1) % 8);
        if (pressed & J_LEFT)  cpos = (uint8_t)((cpos + 7) % 8);
        if (pressed) draw_row(R_NAME);
        return SCR_STAY;
    }

    if (pressed & J_B) return SCR_GALAXY;
    if (pressed & J_UP)   { row = (uint8_t)((row + nrows() - 1) % nrows()); }
    if (pressed & J_DOWN) { row = (uint8_t)((row + 1) % nrows()); }
    if (row != old) { draw_row(old); draw_row(row); set_hint(); say(""); return SCR_STAY; }

    if (pressed & J_RIGHT) dir = 1;
    if (pressed & J_LEFT)  dir = -1;
    if (pressed & J_A && row == R_NAME && d->hull != HULL_NONE) {
        if (fleets_use()) { say("SHIPS EXIST"); return SCR_STAY; }
        memset(ebuf, ' ', 8); ebuf[8] = 0;
        memcpy(ebuf, d->name, strlen(d->name));
        editing = 1; cpos = 0;
        set_hint(); draw_row(R_NAME);
        return SCR_STAY;
    }
    if (pressed & J_SELECT) {                      /* AUTO: best modules for this hull from your technology */
        if (d->hull == HULL_NONE || d->hull > HULL_CRUISER) { say("NO AUTO FOR HULL"); return SCR_STAY; }
        if (fleets_use()) { say("SHIPS EXIST"); return SCR_STAY; }
        { Design n; design_auto(d->hull, &n); memcpy(d->mod, n.mod, sizeof d->mod); }
        say("AUTO DESIGN");
        redraw();
        return SCR_STAY;
    }
    if (!dir) return SCR_STAY;

    if (row == R_SLOT) {
        slot = (uint8_t)((slot + NUM_SHIPS + dir) % NUM_SHIPS);
        if (row >= nrows()) row = R_SLOT;
        say("");
        redraw();
        return SCR_STAY;
    }
    if (fleets_use()) { say("SHIPS EXIST"); return SCR_STAY; }
    if (row == R_HULL) {
        change_hull(dir);
        if (row >= nrows()) row = R_HULL;
        redraw();
    } else if (row >= R_MOD && d->hull != HULL_NONE) {
        change_mod(dir);
        draw_row(row);
        draw_stats();
    }
    return SCR_STAY;
}
