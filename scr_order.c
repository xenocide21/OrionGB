#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* Fleet orders: pick how many ships of each type to send (A = choose a target on the
 * map), or run a local action: colonize, load or unload population. */

#define VIS       6            /* design rows shown at once */
#define ROW_Y0    3
#define ACT_Y0    10
#define A_COLONIZE 0
#define A_LOAD     1
#define A_UNLOAD   2
#define A_INVADE   3
#define NACT       4

static uint8_t row;            /* 0..nl-1 = designs in this fleet, nl.. = actions */
static uint8_t top;            /* first visible design row */
static uint8_t lst[NUM_SHIPS]; /* design slots present in the fleet */
static uint8_t nl;
static char msg[20];

static Fleet *fl(void) { return &g.fleets[ord.fleet]; }

static void build_lst(void)
{
    Fleet *f = fl();
    uint8_t t;
    nl = 0;
    for (t = 0; t < NUM_SHIPS; t++) if (f->n[t]) lst[nl++] = t;
    if (row >= nl + NACT) row = (uint8_t)(nl + NACT - 1);
}

static uint8_t action_ok(uint8_t a)
{
    Fleet *f = fl();
    Planet *p = &g.planets[f->loc];
    uint8_t tr = fleet_hull_n(f, HULL_TRANSPORT);
    switch (a) {
    case A_COLONIZE: return can_colonize(ord.fleet);
    case A_INVADE:   return can_invade(ord.fleet);
    case A_LOAD:     return tr && p->owner == f->owner && p->pop > 10 && f->cargo < tr * 10;
    case A_UNLOAD:   return f->cargo && p->owner == f->owner && p->pop < p->max_pop;
    }
    return 0;
}

/* r = position in the combined list (designs first, then actions) */
static void draw_row(uint8_t r)
{
    Fleet *f = fl();
    uint8_t hi = (r == row), y, ok, pal;
    char b[8], nm[12];
    char *e;

    if (r < nl) {
        if (r < top || r >= top + VIS) return;
        y = (uint8_t)(ROW_Y0 + r - top);
        pal = hi ? PAL_HILITE : PAL_UI;
        fill(0, y, SCREEN_W, 1, T_BLANK, pal);
        if (hi) put_tile(0, y, '>' - 32, pal);
        design_name(f->owner, lst[r], nm);
        text(2, y, nm, pal);
        e = fmt_u(b, ord.cnt[lst[r]]);
        *e++ = '/';
        fmt_u(e, f->n[lst[r]]);
        text_rw(13, y, b, 6, hi ? pal : PAL_GOLD);
    } else {
        uint8_t a = (uint8_t)(r - nl);
        y = (uint8_t)(ACT_Y0 + a);
        ok = action_ok(a);
        pal = hi ? PAL_HILITE : (ok ? (a == A_COLONIZE ? PAL_GREEN : (a == A_INVADE ? PAL_RED : PAL_BLUE)) : PAL_DIM);
        fill(0, y, SCREEN_W, 1, T_BLANK, pal);
        if (hi) put_tile(0, y, '>' - 32, pal);
        text(2, y, a == A_COLONIZE ? "COLONIZE" : (a == A_LOAD ? "LOAD POPULATION" : (a == A_UNLOAD ? "UNLOAD POPULATION" : "INVADE PLANET")), pal);
    }
}

static void draw_info(void)
{
    Fleet *f = fl();
    char b[20];
    char *e;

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

static void redraw_all(void)
{
    uint8_t r, y;
    for (y = ROW_Y0; y < ROW_Y0 + VIS; y++) fill(0, y, SCREEN_W, 1, T_BLANK, PAL_UI);
    for (r = 0; r < nl + NACT; r++) draw_row(r);
    draw_info();
}

void order_enter(void) BANKED
{
    Fleet *f = fl();
    char b[24];

    row = 0;
    top = 0;
    msg[0] = 0;
    build_lst();
    strcpy(b, "FLEET ");
    fmt_u(b + 6, (uint16_t)(ord.fleet + 1));
    header(b, g.turn);
    text(1, 2, "SEND:", PAL_DIM);
    text(7, 2, sys_name[f->loc], PAL_GOLD);
    hline(0, 9, SCREEN_W);
    hline(0, 14, SCREEN_W);
    redraw_all();
    footer("A:SEND +:QTY B:BACK");
}

uint8_t order_update(uint8_t keys, uint8_t pressed) BANKED
{
    Fleet *f = fl();
    uint8_t old = row, t, any = 0, old_top = top, n = (uint8_t)(nl + NACT);
    (void)keys;

    if (pressed & J_B) return SCR_FLEET;

    if (pressed & J_UP)   row = (uint8_t)((row + n - 1) % n);
    if (pressed & J_DOWN) row = (uint8_t)((row + 1) % n);
    if (row < nl) {
        if (row < top) top = row;
        if (row >= top + VIS) top = (uint8_t)(row - VIS + 1);
    }
    if (top != old_top) redraw_all();
    else if (row != old) { draw_row(old); draw_row(row); }

    if (row < nl) {
        t = lst[row];
        if ((pressed & J_RIGHT) && ord.cnt[t] < f->n[t]) { ord.cnt[t]++; draw_row(row); }
        if ((pressed & J_LEFT) && ord.cnt[t] > 0)        { ord.cnt[t]--; draw_row(row); }
    }

    if (pressed & J_A) {
        if (row < nl) {
            for (t = 0; t < NUM_SHIPS; t++) any = (uint8_t)(any | ord.cnt[t]);
            if (!any) { say("SELECT SHIPS FIRST"); draw_info(); }
            else {
                ord.active = 1;
                g.sel = f->loc;
                return SCR_GALAXY;
            }
        } else {
            uint8_t a = (uint8_t)(row - nl);
            if (!action_ok(a)) {
                if (a == A_COLONIZE && g.planets[f->loc].owner == NO_OWNER && fleet_hull_n(f, HULL_COLONIZER)) {
                    char nm[17], mb[22];
                    tech_name(colony_need_tech(f->owner, g.planets[f->loc].type), nm);
                    strcpy(mb, "NEED "); strcat(mb, nm);
                    say(mb);
                    draw_info();
                    return SCR_STAY;
                }
                say(a == A_COLONIZE ? "NEEDS FREE WORLD" : (a == A_LOAD ? "NO ONE TO LOAD" : (a == A_UNLOAD ? "NOTHING TO UNLOAD" : "NO TARGET/TROOPS")));
                draw_info();
            } else if (a == A_COLONIZE) {
                do_colonize(ord.fleet);
                if (g.fleets[ord.fleet].owner == NO_OWNER) return SCR_GALAXY;   /* last ship used */
                for (t = 0; t < NUM_SHIPS; t++) if (ord.cnt[t] > f->n[t]) ord.cnt[t] = f->n[t];
                say("COLONY FOUNDED!");
                build_lst();
                redraw_all();
            } else if (a == A_INVADE) {
                t = do_invade(ord.fleet);
                if (g.fleets[ord.fleet].owner == NO_OWNER) return SCR_GALAXY;
                if (t == 2) say("PLANET CAPTURED!");
                else say("INVASION REPELLED");
                for (t = 0; t < NUM_SHIPS; t++) if (ord.cnt[t] > f->n[t]) ord.cnt[t] = f->n[t];
                build_lst();
                redraw_all();
            } else if (a == A_LOAD) {
                pop_load(ord.fleet);
                say("POPULATION LOADED");
                redraw_all();
            } else {
                pop_unload(ord.fleet);
                say("POPULATION LANDED");
                redraw_all();
            }
        }
    }
    return SCR_STAY;
}
