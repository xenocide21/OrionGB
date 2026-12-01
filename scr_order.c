#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* Fleet orders: pick how many ships of each type to send (A = choose a target on the
 * map), or run a local action: colonize, load or unload population. */

#define ROWS      10           /* 6 ship types + 4 actions */
#define ROW_Y0    3
#define A_COLONIZE 6
#define A_LOAD     7
#define A_UNLOAD   8
#define A_INVADE   9

static uint8_t row;
static char msg[20];

static Fleet *fl(void) { return &g.fleets[ord.fleet]; }

static uint8_t action_ok(uint8_t r)
{
    Fleet *f = fl();
    Planet *p = &g.planets[f->loc];
    switch (r) {
    case A_COLONIZE: return can_colonize(ord.fleet);
    case A_INVADE:   return can_invade(ord.fleet);
    case A_LOAD:     return f->n[SH_TRANSPORT] && p->owner == f->owner && p->pop > 10 &&
                            f->cargo < f->n[SH_TRANSPORT] * 10;
    case A_UNLOAD:   return f->cargo && p->owner == f->owner && p->pop < p->max_pop;
    }
    return 0;
}

static void draw_row(uint8_t r)
{
    Fleet *f = fl();
    uint8_t y = (uint8_t)(ROW_Y0 + r + (r >= A_COLONIZE ? 1 : 0));
    uint8_t hi = (r == row);
    uint8_t ok = (r < NUM_SHIPS) ? (f->n[r] != 0) : action_ok(r);
    uint8_t pal = hi ? PAL_HILITE : (ok ? PAL_UI : PAL_DIM);
    char b[8];
    char *e;

    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (hi) put_tile(0, y, '>' - 32, pal);
    if (r < NUM_SHIPS) {
        text(2, y, ship_info[r].name, pal);
        e = fmt_u(b, ord.cnt[r]);
        *e++ = '/';
        fmt_u(e, f->n[r]);
        text_rw(13, y, b, 6, pal);
    } else {
        text(2, y, r == A_COLONIZE ? "COLONIZE" : (r == A_LOAD ? "LOAD POPULATION" : (r == A_UNLOAD ? "UNLOAD POPULATION" : "INVADE PLANET")), pal);
    }
}

static void draw_info(void)
{
    Fleet *f = fl();
    char b[20];
    char *e;
    uint8_t t, n = 0, tgt = 0;

    for (t = 0; t < NUM_SHIPS; t++) n = (uint8_t)(n + ord.cnt[t]);
    (void)tgt;
    strcpy(b, "CARGO ");
    e = fmt_tenths(b + 6, f->cargo);
    strcpy(e, " POP");
    text_w(1, 15, b, 19, PAL_UI);
    text_w(1, 16, msg, 19, PAL_GOLD);
}

static void say(const char *s)
{
    strncpy(msg, s, 19);
    msg[19] = 0;
}

void order_enter(void) BANKED
{
    Fleet *f = fl();
    uint8_t r;
    char b[24];

    row = 0;
    msg[0] = 0;
    strcpy(b, "FLEET ");
    fmt_u(b + 6, (uint16_t)(ord.fleet + 1));
    header(b, g.turn);
    text(1, 2, "SEND:", PAL_DIM);
    text(7, 2, sys_name[f->loc], PAL_GOLD);
    for (r = 0; r < ROWS; r++) draw_row(r);
    hline(0, 10 - 1 + 0, SCREEN_W);
    hline(0, 14, SCREEN_W);
    draw_info();
    footer("A:SEND +:QTY B:BACK");
}

static void redraw_all(void)
{
    uint8_t r;
    for (r = 0; r < ROWS; r++) draw_row(r);
    draw_info();
}

uint8_t order_update(uint8_t keys, uint8_t pressed) BANKED
{
    Fleet *f = fl();
    uint8_t old = row, t, any = 0;
    (void)keys;

    if (pressed & J_B) return SCR_FLEET;

    if (pressed & J_UP)   row = (uint8_t)((row + ROWS - 1) % ROWS);
    if (pressed & J_DOWN) row = (uint8_t)((row + 1) % ROWS);
    if (row != old) { draw_row(old); draw_row(row); }

    if (row < NUM_SHIPS) {
        if ((pressed & J_RIGHT) && ord.cnt[row] < f->n[row]) { ord.cnt[row]++; draw_row(row); }
        if ((pressed & J_LEFT) && ord.cnt[row] > 0)          { ord.cnt[row]--; draw_row(row); }
    }

    if (pressed & J_A) {
        if (row < NUM_SHIPS) {
            for (t = 0; t < NUM_SHIPS; t++) any = (uint8_t)(any | ord.cnt[t]);
            if (!any) { say("SELECT SHIPS FIRST"); draw_info(); }
            else {
                ord.active = 1;
                g.sel = f->loc;
                return SCR_GALAXY;
            }
        } else if (!action_ok(row)) {
            say(row == A_COLONIZE ? "NEEDS FREE WORLD" : (row == A_LOAD ? "NO ONE TO LOAD" : (row == A_UNLOAD ? "NOTHING TO UNLOAD" : "NO TARGET/TROOPS")));
            draw_info();
        } else if (row == A_COLONIZE) {
            do_colonize(ord.fleet);
            if (g.fleets[ord.fleet].owner == NO_OWNER) return SCR_GALAXY;   /* last ship used */
            for (t = 0; t < NUM_SHIPS; t++) if (ord.cnt[t] > f->n[t]) ord.cnt[t] = f->n[t];
            say("COLONY FOUNDED!");
            redraw_all();
        } else if (row == A_INVADE) {
            t = do_invade(ord.fleet);
            if (g.fleets[ord.fleet].owner == NO_OWNER) return SCR_GALAXY;
            if (t == 2) say("PLANET CAPTURED!");
            else say("INVASION REPELLED");
            for (t = 0; t < NUM_SHIPS; t++) if (ord.cnt[t] > f->n[t]) ord.cnt[t] = f->n[t];
            redraw_all();
        } else if (row == A_LOAD) {
            pop_load(ord.fleet);
            say("POPULATION LOADED");
            redraw_all();
        } else {
            pop_unload(ord.fleet);
            say("POPULATION LANDED");
            redraw_all();
        }
    }
    return SCR_STAY;
}
