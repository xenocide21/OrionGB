#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * Production: five ratio bars that split the planet's production.
 *   UP/DOWN  pick a bar          LEFT/RIGHT  -5% / +5% (the others give or take the difference)
 *   A        lock / unlock the bar (a locked bar keeps its value)
 *   SELECT   change the ship type the SHIP bar builds
 *   START    relocate: new ships fly to another of your systems
 */

#define ROW_Y0 5

static uint8_t row;

static uint8_t locked(uint8_t r) { return (uint8_t)((g.planets[g.sel].lock >> r) & 1); }

static void draw_bar(uint8_t r)
{
    Planet *p = &g.planets[g.sel];
    uint8_t y = (uint8_t)(ROW_Y0 + r);
    uint8_t hi = (r == row);
    uint8_t eff[NUM_SL];
    uint8_t forced;
    char b[8];
    char *e;

    planet_alloc(g.sel, eff);
    forced = (uint8_t)(eff[r] != p->sl[r]);
    fill(0, y, SCREEN_W, 1, T_BLANK, hi ? PAL_HILITE : PAL_UI);
    if (hi) put_tile(0, y, '>' - 32, PAL_HILITE);
    text(1, y, sl_name[r], locked(r) ? PAL_RED : (hi ? PAL_HILITE : PAL_UI));
    bar(5, y, 8, eff[r], forced ? PAL_GOLD : (hi ? PAL_HILITE : PAL_GREEN));
    e = fmt_u(b, eff[r]);
    *e++ = '%';
    *e = 0;
    text_rw(14, y, b, 4, hi ? PAL_HILITE : PAL_UI);
    if (locked(r)) text(18, y, "LK", PAL_RED);
}

static void draw_bars(void)
{
    uint8_t r;
    for (r = 0; r < NUM_SL; r++) draw_bar(r);
}

static uint16_t share(uint8_t r)           /* tenths of PP this bar gets per turn */
{
    uint8_t eff[NUM_SL];
    planet_alloc(g.sel, eff);
    return (uint16_t)((uint32_t)planet_prod(g.sel) * eff[r] / 100);
}

static void eta_text(char *d, uint16_t left, uint16_t per)
{
    char *e;
    uint16_t t;
    if (!per) { strcpy(d, "NO PROGRESS"); return; }
    t = (uint16_t)((left + per - 1) / per);
    if (t < 1) t = 1;
    strcpy(d, "NEXT IN ");
    e = fmt_u(d + 8, t);
    strcpy(e, t == 1 ? " TURN" : " TURNS");
}

static void draw_top(void)
{
    Planet *p = &g.planets[g.sel];
    char b[24];
    char *e;
    strcpy(b, "PRODUCTION ");
    e = fmt_tenths(b + 11, planet_prod(g.sel));
    strcpy(e, " PP");
    text_w(1, 2, b, 19, PAL_GOLD);
    strcpy(b, "FACT ");
    e = fmt_u(b + 5, p->fact);
    *e++ = '/';
    e = fmt_u(e, fact_max(g.sel));
    strcpy(e, "  RSV ");
    fmt_u(e + 6, (uint16_t)(p->reserve / 10));
    text_w(1, 3, b, 19, PAL_UI);
}

static void draw_detail(void)
{
    Planet *p = &g.planets[g.sel];
    char b[24], c[24];
    char *e;
    uint16_t cost, left, tc;
    uint8_t o = p->owner, eff[NUM_SL];

    b[0] = 0;
    c[0] = 0;
    switch (row) {
    case SL_SHIP:
        strcpy(b, ship_info[p->ship].name);
        strcat(b, " ");
        fmt_tenths(b + strlen(b), ship_cost(o, p->ship));
        if (!mod_on(g.sel, MOD_SHIPYARD)) strcpy(c, "NO SHIPYARD: ->RSV");
        else if (!ship_unlocked(o, p->ship)) strcpy(c, "NEEDS STARSHIP TECH");
        else eta_text(c, (uint16_t)(ship_cost(o, p->ship) > p->sprog ? ship_cost(o, p->ship) - p->sprog : 0), share(SL_SHIP));
        break;
    case SL_DEF:
        strcpy(b, "BASES ");
        e = fmt_u(b + 6, p->bases);
        strcpy(e, "/9 COST ");
        fmt_tenths(e + 8, base_cost(o));
        if (p->bases >= MAX_BASES) strcpy(c, "MAX: OVERFLOW->RSV");
        else eta_text(c, (uint16_t)(base_cost(o) > p->dprog ? base_cost(o) - p->dprog : 0), share(SL_DEF));
        break;
    case SL_IND:
        strcpy(b, "FACTORY COST ");
        fmt_tenths(b + 13, fact_cost(o));
        if (p->fact >= fact_max(g.sel)) strcpy(c, "MAX: OVERFLOW->RSV");
        else eta_text(c, (uint16_t)(fact_cost(o) > p->iprog ? fact_cost(o) - p->iprog : 0), share(SL_IND));
        break;
    case SL_ECO:
        strcpy(b, "WASTE ");
        e = fmt_u(b + 6, p->waste);
        strcpy(e, "  CLEANS ");
        fmt_u(e + 9, waste_gen(g.sel));
        tc = 0;
        switch (terra_task(g.sel, &tc)) {
        case 1: strcpy(c, "TERRAFORMING SIZE"); break;
        case 2: strcpy(c, "CHANGING CLIMATE"); break;
        case 3: strcpy(c, "ENRICHING SOIL"); break;
        default: strcpy(c, "THEN FOOD, GROWTH"); break;
        }
        break;
    default:
        strcpy(b, "RESEARCH ");
        e = fmt_tenths(b + 9, planet_rp(g.sel));
        strcpy(e, "/TURN");
        strcpy(c, "SHARED EMPIRE-WIDE");
        break;
    }
    text_w(1, 12, b, 19, PAL_UI);
    text_w(1, 13, c, 19, PAL_DIM);

    planet_alloc(g.sel, eff);
    if (eff[SL_ECO] != p->sl[SL_ECO]) text_w(1, 14, "ECO RAISED: WASTE", 19, PAL_GOLD);
    else text_w(1, 14, "", 19, PAL_UI);

    if (p->mod_build != NO_MOD) {
        mod_info(p->mod_build, c, 0, 0, &cost, 0);
        strcpy(b, "RSV BUILDS ");
        strcat(b, c);
        left = (uint16_t)(((uint32_t)p->mprog * 100) / cost);
        text_w(1, 15, b, 19, PAL_GOLD);
        (void)left;
    } else {
        text_w(1, 15, p->reserve ? "RSV SPEEDS SHIPS" : "", 19, PAL_DIM);
    }
    if (p->reloc != NO_DEST) {
        strcpy(b, "SHIPS GO TO ");
        strncat(b, sys_name[p->reloc], 7);
        text_w(1, 16, b, 19, PAL_BLUE);
    } else {
        text_w(1, 16, "SEL:SHIP ST:RELOC", 19, PAL_DIM);
    }
}

void build_enter(void) BANKED
{
    Planet *p = &g.planets[g.sel];
    header(sys_name[g.sel], g.turn);
    row = 0;
    draw_top();
    hline(0, 4, SCREEN_W);
    draw_bars();
    hline(0, 11, SCREEN_W);
    draw_detail();
    footer(p->owner == g.player ? "A:LOCK  B:BACK" : "B:BACK");
}

static void refresh(void)
{
    draw_top();
    draw_bars();
    draw_detail();
}

uint8_t build_update(uint8_t keys, uint8_t pressed) BANKED
{
    Planet *p = &g.planets[g.sel];
    uint8_t old = row, t;
    (void)keys;

    if (pressed & J_B) return SCR_PLANET;
    if (pressed & J_UP)   row = (uint8_t)((row + NUM_SL - 1) % NUM_SL);
    if (pressed & J_DOWN) row = (uint8_t)((row + 1) % NUM_SL);
    if (row != old) {
        draw_bar(old);
        draw_bar(row);
        draw_detail();
        return SCR_STAY;
    }
    if (pressed & J_RIGHT) { if (slider_set(g.sel, row, (uint8_t)(p->sl[row] + 5))) refresh(); }
    if (pressed & J_LEFT)  { if (p->sl[row] >= 5 && slider_set(g.sel, row, (uint8_t)(p->sl[row] - 5))) refresh(); }
    if (pressed & J_A) {
        p->lock ^= (uint8_t)(1u << row);
        draw_bar(row);
    }
    if (pressed & J_SELECT) {                         /* next ship type you can build */
        for (t = 1; t <= NUM_SHIPS; t++) {
            uint8_t s = (uint8_t)((p->ship + t) % NUM_SHIPS);
            if (ship_unlocked(p->owner, s)) {
                if (s != p->ship) p->sprog = 0;
                p->ship = s;
                break;
            }
        }
        draw_top();
        draw_detail();
    }
    if (pressed & J_START) {
        ord.active = 1;
        ord.reloc = 1;
        ord.fleet = g.sel;
        return SCR_GALAXY;
    }
    return SCR_STAY;
}
