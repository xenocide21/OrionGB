#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* Colonies: every planet you own, what it is working on, and where the credits go. */

#define VISIBLE 8
#define LIST_Y  3

static uint8_t idx[MAX_SYSTEMS];
static uint8_t count;
static uint8_t cur, top;

static void build_list(void)
{
    uint8_t i;
    count = 0;
    for (i = 0; i < NUM_SYSTEMS; i++) if (g.planets[i].owner == g.player) idx[count++] = i;
}

static void draw_row(uint8_t pos)
{
    uint8_t y = (uint8_t)(LIST_Y + pos - top);
    uint8_t pal = (pos == cur && pos < count) ? PAL_HILITE : PAL_UI;
    char b[12];
    Planet *p;

    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (pos >= count) return;
    p = &g.planets[idx[pos]];
    if (pos == cur) put_tile(0, y, '>' - 32, pal);
    text_w(1, y, sys_name[idx[pos]], 8, pal);
    fmt_tenths(b, p->pop);
    text_rw(9, y, b, 5, pal);
    if (p->flags & PF_STARVE) {
        text(14, y, "STARVE", pos == cur ? PAL_HILITE : PAL_RED);
    } else if (p->flags & PF_WASTE) {
        text(15, y, "WASTE", pos == cur ? PAL_HILITE : PAL_GOLD);
    } else {                                   /* what the planet is mostly working on */
        uint8_t eff[NUM_SL], k, best = 0;
        char *e = b;
        planet_alloc(idx[pos], eff);
        for (k = 1; k < NUM_SL; k++) if (eff[k] > eff[best]) best = k;
        strcpy(b, sl_name[best]);
        e = b + strlen(b);
        e = fmt_u(e, eff[best]);
        text(15, y, b, pos == cur ? PAL_HILITE : sl_pal[best]);
    }
}

static void draw_money(void)
{
    uint16_t tax, trade, upk;
    int16_t net;
    RaceState *me = &g.races[g.player];
    char b[24];
    char *e;

    credits_parts(g.player, &tax, &trade, &upk);
    net = (int16_t)((int16_t)(tax + trade) - (int16_t)upk);

    strcpy(b, "TAX +");
    e = fmt_u(b + 5, tax);
    strcpy(e, "  TRADE +");
    fmt_u(e + 9, trade);
    text_w(1, 12, b, 19, PAL_GOLD);

    strcpy(b, "UPKEEP -");
    e = fmt_u(b + 8, upk);
    strcpy(e, " SHIPS+MODS");
    text_w(1, 13, b, 19, upk ? PAL_RED : PAL_DIM);

    strcpy(b, "NET ");
    e = b + 4;
    if (net < 0) { *e++ = '-'; net = (int16_t)-net; } else *e++ = '+';
    e = fmt_u(e, (uint16_t)net);
    strcpy(e, " PER TURN");
    text_w(1, 14, b, 19, (me->credits < 9999 && net < 0) ? PAL_RED : PAL_GREEN);

    strcpy(b, "BANK ");
    e = fmt_u(b + 5, me->credits);
    if (me->broke) strcpy(e, "  BROKE!");
    text_w(1, 15, b, 19, me->broke ? PAL_RED : PAL_GOLD);

    strcpy(b, "RESEARCH ");
    e = fmt_tenths(b + 9, rp_income(g.player));
    strcpy(e, "/TURN");
    text_w(1, 16, b, 19, PAL_BLUE);
}

void colonies_enter(void) BANKED
{
    uint8_t i;
    build_list();
    if (cur >= count) cur = 0;
    if (cur < top) top = cur;
    if (cur >= top + VISIBLE) top = (uint8_t)(cur - VISIBLE + 1);

    header("COLONIES", g.turn);
    text(1, 2, "SYSTEM", PAL_DIM);
    text(11, 2, "POP", PAL_DIM);
    text(15, 2, "FOCUS", PAL_DIM);
    for (i = 0; i < VISIBLE; i++) draw_row(top + i);
    hline(0, 11, SCREEN_W);
    draw_money();
    footer("A:VIEW  B:BACK");
}

uint8_t colonies_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = cur, old_top = top, i;
    (void)keys;

    if (pressed & J_B) return SCR_GALAXY;
    if (!count) return SCR_STAY;
    if ((pressed & J_UP) && cur > 0) cur--;
    if ((pressed & J_DOWN) && cur + 1 < count) cur++;
    if (cur < top) top = cur;
    if (cur >= top + VISIBLE) top = (uint8_t)(cur - VISIBLE + 1);
    if (top != old_top) {
        for (i = 0; i < VISIBLE; i++) draw_row(top + i);
    } else if (cur != old) {
        draw_row(old);
        draw_row(cur);
    }
    if (pressed & J_A) {
        g.sel = idx[cur];
        back_to = SCR_COLONIES;
        return SCR_PLANET;
    }
    return SCR_STAY;
}
