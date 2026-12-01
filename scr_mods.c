#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * Modules: buildings for one planet. Most are unlocked by technology; every one costs credits
 * each turn to keep running. Building draws on the planet's RESERVE (production that the bars
 * could not use), so push the IND bar past the factory limit - or let a maxed DEF bar overflow -
 * to pay for them.
 */

#define VISIBLE 9
#define LIST_Y  2

static uint8_t cur, top;

static void draw_row(uint8_t m)
{
    Planet *p = &g.planets[g.sel];
    uint8_t y = (uint8_t)(LIST_Y + m - top);
    uint8_t hi = (m == cur);
    uint8_t pal = hi ? PAL_HILITE : PAL_UI;
    char nm[16], b[12];
    uint16_t cost;

    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (hi) put_tile(0, y, '>' - 32, pal);
    mod_info(m, nm, 0, 0, &cost, 0);
    if ((p->mods >> m) & 1) {
        text(2, y, nm, pal);
        text_rw(14, y, g.races[g.player].broke && m != MOD_SHIPYARD && m != MOD_BANK && m != MOD_STOCK ? "OFF" : "BUILT", 6,
                hi ? PAL_HILITE : PAL_GREEN);
    } else if (p->mod_build == m) {
        text(2, y, nm, pal);
        fmt_u(b, (uint16_t)(((uint32_t)p->mprog * 100) / cost));
        strcat(b, "%");
        text_rw(14, y, b, 6, hi ? PAL_HILITE : PAL_GOLD);
    } else if (mod_can_build(g.sel, m)) {
        text(2, y, nm, pal);
        fmt_tenths(b, cost);
        text_rw(14, y, b, 6, pal);
    } else {
        text(2, y, nm, hi ? PAL_HILITE : PAL_DIM);
        text_rw(15, y, "LOCK", 5, hi ? PAL_HILITE : PAL_DIM);
    }
}

static void draw_list(void)
{
    uint8_t i;
    for (i = 0; i < VISIBLE && (uint8_t)(top + i) < NUM_MODS; i++) draw_row((uint8_t)(top + i));
}

static void draw_detail(void)
{
    Planet *p = &g.planets[g.sel];
    char l1[24], l2[24], b[24];
    char *e;
    uint16_t cost;
    uint8_t up;

    mod_info(cur, 0, l1, l2, &cost, &up);
    text_w(1, 12, l1, 19, PAL_UI);
    text_w(1, 13, l2, 19, PAL_UI);
    strcpy(b, "COST ");
    e = fmt_tenths(b + 5, cost);
    strcpy(e, "  UPKEEP ");
    e = fmt_u(e + 9, up);
    strcpy(e, "/T");
    text_w(1, 14, b, 19, PAL_DIM);
    strcpy(b, "RESERVE ");
    e = fmt_tenths(b + 8, p->reserve);
    if (p->mod_build != NO_MOD && p->mod_build != cur) strcpy(e, "  BUSY");
    text_w(1, 15, b, 19, PAL_GOLD);
}

void mods_enter(void) BANKED
{
    cur = 0;
    top = 0;
    header(sys_name[g.sel], g.turn);
    text(1, 1, "MODULES", PAL_GOLD);
    draw_list();
    hline(0, 11, SCREEN_W);
    draw_detail();
    footer("A:BUILD  B:BACK");
}

uint8_t mods_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = cur, old_top = top;
    Planet *p = &g.planets[g.sel];
    (void)keys;

    if (pressed & J_B) return SCR_PLANET;
    if ((pressed & J_UP) && cur > 0) cur--;
    if ((pressed & J_DOWN) && cur + 1 < NUM_MODS) cur++;
    if (cur < top) top = cur;
    if (cur >= top + VISIBLE) top = (uint8_t)(cur - VISIBLE + 1);
    if (top != old_top) {
        fill(0, LIST_Y, SCREEN_W, VISIBLE, T_BLANK, PAL_UI);
        draw_list();
        draw_detail();
    } else if (cur != old) {
        draw_row(old);
        draw_row(cur);
        draw_detail();
    }
    if ((pressed & J_A) && mod_can_build(g.sel, cur)) {
        mod_start(g.sel, cur);
        draw_list();
        draw_detail();
    }
    return SCR_STAY;
}
