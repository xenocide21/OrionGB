#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * Technology: four categories, eight tiers each. Every tier offers TWO technologies and you can
 * research only one of them; the other has to come from another race (trade, or a gift).
 * All research points from all planets go into the one technology being researched.
 *
 *   UP/DOWN     pick a category        LEFT/RIGHT  pick option A or B
 *   A           research the highlighted option
 *   START       list of the technologies you know
 */

#define CAT_Y0 3
#define OPT_Y  12

static const char *const catab[NUM_CATS] = { "CN", "PL", "SH", "CP" };
static const uint8_t cat_pal[NUM_CATS] = { PAL_GOLD, PAL_GREEN, PAL_BLUE, PAL_RED };   /* one colour per field */
static uint8_t row, opt_sel, view;          /* view 0 = categories, 1 = known list */
static uint8_t owned[NUM_TECH];
static uint8_t n_owned, ltop, lcur;

static RaceState *me(void) { return &g.races[g.player]; }

static uint8_t pct_done(void)
{
    RaceState *r = me();
    uint32_t cost;
    if (r->rcat == 0xFF) return 0;
    cost = tech_tier_cost(r->tier[r->rcat]);
    cost = ((uint32_t)r->rp * 100) / cost;
    return (cost > 100) ? 100 : (uint8_t)cost;
}

static void draw_cat(uint8_t c)
{
    RaceState *r = me();
    uint8_t y = (uint8_t)(CAT_Y0 + c * 2);
    uint8_t hi = (c == row);
    uint8_t pal = hi ? PAL_HILITE : PAL_UI;
    char b[20], nm[20];
    char *e;

    fill(0, y, SCREEN_W, 2, T_BLANK, pal);
    if (hi) put_tile(0, y, '>' - 32, pal);
    text(2, y, cat_name[c], hi ? pal : cat_pal[c]);
    strcpy(b, "T");
    e = fmt_u(b + 1, r->tier[c]);
    strcpy(e, "/8");
    text_rw(15, y, b, 5, hi ? pal : cat_pal[c]);

    if (r->tier[c] >= TIERS) {
        text(2, (uint8_t)(y + 1), "ALL RESEARCHED", hi ? PAL_HILITE : PAL_GREEN);
    } else if (r->rcat == c) {
        tech_name(tech_idx(c, r->tier[c], r->ropt), nm);
        text_w(2, (uint8_t)(y + 1), nm, 17, hi ? PAL_HILITE : PAL_GOLD);
        e = fmt_u(b, pct_done());
        strcpy(e, "%");
        text_rw(15, (uint8_t)(y + 1), b, 5, hi ? PAL_HILITE : PAL_GOLD);
    } else {
        text(2, (uint8_t)(y + 1), "CHOOSE A TECH", hi ? PAL_HILITE : PAL_DIM);
    }
}

static void draw_opts(void)
{
    RaceState *r = me();
    uint8_t c = row, t = r->tier[c], o, y;
    char nm[20], fx[24];

    fill(0, OPT_Y + 1, SCREEN_W, 4, T_BLANK, PAL_UI);
    if (t >= TIERS) {
        text(1, OPT_Y + 1, "CATEGORY COMPLETE", PAL_GREEN);
        return;
    }
    for (o = 0; o < 2; o++) {
        uint8_t idx = tech_idx(c, t, o);
        uint8_t hi = (o == opt_sel);
        uint8_t pal = hi ? PAL_HILITE : PAL_UI;
        y = (uint8_t)(OPT_Y + 1 + o * 2);
        tech_name(idx, nm);
        tech_fx_text(idx, fx);
        fill(0, y, SCREEN_W, 2, T_BLANK, pal);
        text(1, y, o ? "B" : "A", hi ? pal : cat_pal[c]);
        text_w(3, y, nm, 17, pal);
        if (tech_has(g.player, idx)) text_rw(15, y, "OWNED", 5, hi ? PAL_HILITE : PAL_GREEN);
        else if (r->rcat == c && r->ropt == o) text_rw(15, y, "NOW", 5, hi ? PAL_HILITE : PAL_GOLD);
        text_w(3, (uint8_t)(y + 1), fx, 17, hi ? PAL_HILITE : PAL_DIM);
    }
}

static void draw_rp(void)
{
    char b[24];
    char *e;
    strcpy(b, "RESEARCH ");
    e = fmt_tenths(b + 9, rp_income(g.player));
    strcpy(e, "/TURN");
    text_w(1, 2, b, 19, PAL_UI);
}

static void draw_all(void)
{
    uint8_t c;
    draw_rp();
    for (c = 0; c < NUM_CATS; c++) draw_cat(c);
    hline(0, OPT_Y, SCREEN_W);
    draw_opts();
}

/* ---- Known technologies ----------------------------------------------------------------------- */

#define LIST_Y   2
#define LIST_VIS 12

static void list_row(uint8_t pos)
{
    uint8_t y = (uint8_t)(LIST_Y + pos - ltop);
    uint8_t hi = (pos == lcur);
    uint8_t pal = hi ? PAL_HILITE : PAL_UI;
    char nm[20];
    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (pos >= n_owned) return;
    if (hi) put_tile(0, y, '>' - 32, pal);
    tech_name(owned[pos], nm);
    text(2, y, nm, pal);
    text(18, y, catab[owned[pos] >> 4], hi ? PAL_HILITE : cat_pal[owned[pos] >> 4]);
}

static void list_draw(void)
{
    uint8_t i;
    char fx[24];
    for (i = 0; i < LIST_VIS; i++) list_row((uint8_t)(ltop + i));
    hline(0, 14, SCREEN_W);
    if (n_owned) { tech_fx_text(owned[lcur], fx); text_w(1, 15, fx, 19, PAL_GOLD); }
    else text_w(1, 15, "NOTHING RESEARCHED", 19, PAL_DIM);
}

static void list_enter(void)
{
    uint8_t i;
    n_owned = 0;
    for (i = 0; i < NUM_TECH; i++) if (tech_has(g.player, i)) owned[n_owned++] = i;
    ltop = 0;
    lcur = 0;
    view = 1;
    DISPLAY_OFF;
    screen_reset();
    header("KNOWN TECH", g.turn);
    list_draw();
    footer("B:BACK");
    DISPLAY_ON;
}

static void cats_enter(void)
{
    view = 0;
    DISPLAY_OFF;
    screen_reset();
    header("TECHNOLOGY", g.turn);
    draw_all();
    footer("A:PICK START:LIST");
    DISPLAY_ON;
}

void tech_enter(void) BANKED
{
    RaceState *r = me();
    view = 0;
    row = (r->rcat != 0xFF) ? r->rcat : 0;
    opt_sel = (r->rcat != 0xFF && r->rcat == row) ? r->ropt : 0;
    header("TECHNOLOGY", g.turn);
    draw_all();
    footer("A:PICK START:LIST");
}

uint8_t tech_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = row, old_opt = opt_sel;
    (void)keys;

    if (view == 1) {
        uint8_t ot = ltop, ol = lcur, i;
        if (pressed & (J_B | J_START)) { cats_enter(); return SCR_STAY; }
        if ((pressed & J_UP) && lcur > 0) lcur--;
        if ((pressed & J_DOWN) && lcur + 1 < n_owned) lcur++;
        if (lcur < ltop) ltop = lcur;
        if (lcur >= ltop + LIST_VIS) ltop = (uint8_t)(lcur - LIST_VIS + 1);
        if (ltop != ot) { for (i = 0; i < LIST_VIS; i++) list_row((uint8_t)(ltop + i)); list_draw(); }
        else if (lcur != ol) { list_row(ol); list_row(lcur); list_draw(); }
        return SCR_STAY;
    }

    if (pressed & J_B) return SCR_GALAXY;
    if (pressed & J_START) { list_enter(); return SCR_STAY; }
    if (pressed & J_UP)   row = (uint8_t)((row + NUM_CATS - 1) % NUM_CATS);
    if (pressed & J_DOWN) row = (uint8_t)((row + 1) % NUM_CATS);
    if (pressed & (J_LEFT | J_RIGHT)) opt_sel = (uint8_t)(1 - opt_sel);
    if (row != old) {
        opt_sel = (me()->rcat == row) ? me()->ropt : 0;
        draw_cat(old);
        draw_cat(row);
        draw_opts();
    } else if (opt_sel != old_opt) {
        draw_opts();
    }
    if ((pressed & J_A) && me()->tier[row] < TIERS) {
        tech_set_target(g.player, row, opt_sel);
        draw_all();
    }
    return SCR_STAY;
}
