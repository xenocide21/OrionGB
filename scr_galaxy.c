#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * Galaxy map
 *
 *   row 0        header bar (title + turn)
 *   row 1        rule
 *   rows 2..15   map viewport 10x14 (cols 0..9) | rule (col 10) | info panel (cols 11..19)
 *                The galaxy is WORLD_W x WORLD_H tiles; the viewport scrolls to follow the cursor.
 *   row 16       rule
 *   row 17       footer bar (button hints)
 */

#define MAP_X0   0
#define MAP_Y0   2
#define VIEW_W   10
#define VIEW_H   14
#define PANEL_X  11
#define PANEL_W  9

static const uint8_t cls_pal[4] = { PAL_DIM, PAL_GREEN, PAL_BLUE, PAL_RED };

#define MENU_COUNT 9
#define MENU_W 13
#define MENU_H 12
static const char *const menu_items[MENU_COUNT] = {
    "FLEETS", "COLONIES", "TECH", "DESIGN", "DIPLOMACY", "END TURN", "SAVE GAME", "STAR MAP", "QUIT"
};
static uint8_t menu_open;
static uint8_t menu_sel;
static uint8_t msg_timer;
static uint8_t cam_x, cam_y;     /* world coordinate of the viewport corner */
static uint8_t cur_x, cur_y;     /* free cursor, world coordinate */
static uint8_t over;             /* system under the cursor, or NO_SYS in open space */

#define FOOTER_TEXT "+:MOVE A:ZOOM B:MENU"

/* ---- Drawing ---------------------------------------------------------------- */

static uint8_t on_screen(uint8_t i)
{
    return sys_x[i] >= cam_x && sys_x[i] < cam_x + VIEW_W &&
           sys_y[i] >= cam_y && sys_y[i] < cam_y + VIEW_H;
}

static void draw_star(uint8_t i)
{
    uint8_t kind = (uint8_t)((i * 7 + 1) % 3);
    uint8_t x, y;
    if (!on_screen(i)) return;
    x = (uint8_t)(MAP_X0 + sys_x[i] - cam_x);
    y = (uint8_t)(MAP_Y0 + sys_y[i] - cam_y);
    if (!EXPLORED(i)) put_tile(x, y, '?' - 32, PAL_DIM);          /* never seen */
    else put_tile(x, y, T_STAR_S + kind, cls_pal[sys_class(i)]);
}

/* Dust is a pure function of the world coordinate, so it scrolls consistently. */
static void draw_dust(void)
{
    uint8_t x, y;
    for (y = 0; y < VIEW_H; y++) {
        for (x = 0; x < VIEW_W; x++) {
            uint16_t s = (uint16_t)((cam_x + x) * 7919u + (cam_y + y) * 4001u + 0xACE1u);
            s = (uint16_t)(s * 25173u + 13849u);
            s = (uint16_t)(s * 25173u + 13849u);
            if (((s >> 8) & 0x0F) < 2) {
                put_tile(MAP_X0 + x, MAP_Y0 + y, ((s >> 4) & 1) ? T_DUST1 : T_DUST2, PAL_UI);
            } else {
                put_tile(MAP_X0 + x, MAP_Y0 + y, T_BLANK, PAL_UI);
            }
        }
    }
}

static void draw_edges(void)
{
    /* scroll hints on the rules around the map */
    put_tile(10, 2, cam_y > 0 ? '^' - 32 : T_VLINE, PAL_GOLD);
    put_tile(10, 15, cam_y + VIEW_H < WORLD_H ? 'V' - 32 : T_VLINE, PAL_GOLD);
    put_tile(0, 16, cam_x > 0 ? '<' - 32 : T_HLINE, PAL_GOLD);
    put_tile(9, 16, cam_x + VIEW_W < WORLD_W ? '>' - 32 : T_HLINE, PAL_GOLD);
}

static void draw_map(void)
{
    uint8_t i;
    draw_dust();
    for (i = 0; i < NUM_SYSTEMS; i++) draw_star(i);
    draw_edges();
}

static uint8_t clamp_cam(uint8_t sel, uint8_t half, uint8_t view, uint8_t world)
{
    int16_t c = (int16_t)sel - half;
    if (c < 0) c = 0;
    if (c > world - view) c = (int16_t)(world - view);
    return (uint8_t)c;
}

/* Ships in flight: one blinking marker per travelling fleet, placed along its route. */
static uint8_t tick;

static void ships_draw(void)
{
    uint8_t i, slot = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        int16_t x, y, tot, done;
        if (f->owner == NO_OWNER || f->dest == NO_DEST || menu_open) continue;
        if (f->owner != g.player && !(EXPLORED(f->loc) && EXPLORED(f->dest))) continue;
        tot = fleet_trip(i);
        done = (int16_t)(2 * (tot - f->eta) + 1);
        if (done < 1) done = 1;
        x = (int16_t)((sys_x[f->loc] - cam_x) * 8 + ((int16_t)sys_x[f->dest] - sys_x[f->loc]) * 8 * done / (2 * tot));
        y = (int16_t)((sys_y[f->loc] - cam_y) * 8 + ((int16_t)sys_y[f->dest] - sys_y[f->loc]) * 8 * done / (2 * tot));
        if (x < 0 || y < 0 || x > VIEW_W * 8 - 8 || y > VIEW_H * 8 - 8) continue;
        if (slot >= MAX_SHIP_SPR) break;
        ship_show(slot++, (uint8_t)(MAP_X0 * 8 + x), (uint8_t)(MAP_Y0 * 8 + y),
                  (uint8_t)(race_class(f->owner) + 1), (uint8_t)((tick >> 4) & 1));
    }
    while (slot < MAX_SHIP_SPR) ship_hide(slot++);
}

static void cursor_update(void)
{
    cursor_show(MAP_X0 + cur_x - cam_x, MAP_Y0 + cur_y - cam_y);
    ships_draw();
}

/* Scroll if the cursor drifted to the edge of the viewport. Returns 1 if the map was redrawn. */
static uint8_t follow_cursor(uint8_t force)
{
    uint8_t sx = (uint8_t)(cur_x - cam_x), sy = (uint8_t)(cur_y - cam_y);
    uint8_t nx = cam_x, ny = cam_y;
    uint8_t out = (cur_x < cam_x || cur_x >= cam_x + VIEW_W ||
                   cur_y < cam_y || cur_y >= cam_y + VIEW_H);
    if (force || out || (sx < 1 && cam_x > 0) || (sx > VIEW_W - 2 && cam_x + VIEW_W < WORLD_W)) nx = clamp_cam(cur_x, VIEW_W / 2, VIEW_W, WORLD_W);
    if (force || out || (sy < 1 && cam_y > 0) || (sy > VIEW_H - 2 && cam_y + VIEW_H < WORLD_H)) ny = clamp_cam(cur_y, VIEW_H / 2, VIEW_H, WORLD_H);
    if (nx == cam_x && ny == cam_y) return 0;
    cam_x = nx;
    cam_y = ny;
    DISPLAY_OFF;
    draw_map();
    DISPLAY_ON;
    ships_draw();
    return 1;
}

static void legend_row(uint8_t y, uint8_t pal, const char *label)
{
    put_tile(PANEL_X, y, T_DOT, pal);
    text(PANEL_X + 2, y, label, PAL_UI);
}

static void stat_row(uint8_t y, const char *label, const char *val)
{
    text_w(PANEL_X, y, label, 5, PAL_UI);
    text_rw(PANEL_X + 5, y, val, 4, PAL_UI);
}

static void draw_panel(void)
{
    uint8_t i = g.sel;
    Planet *p = &g.planets[i];
    uint8_t cls = sys_class(i);
    char b[12];

    if (over == NO_SYS) {
        text_w(PANEL_X, 2, "EMPTY", PANEL_W, PAL_DIM);
        text_w(PANEL_X, 3, "DEEP SPACE", PANEL_W, PAL_DIM);
        text_w(PANEL_X, 5, "", PANEL_W, PAL_UI);
        text_w(PANEL_X, 6, "", PANEL_W, PAL_UI);
        text_w(PANEL_X, 7, "", PANEL_W, PAL_UI);
        text_w(PANEL_X, 8, "", PANEL_W, PAL_UI);
    } else if (!EXPLORED(i)) {
        text_w(PANEL_X, 2, "UNKNOWN", PANEL_W, PAL_DIM);
        text_w(PANEL_X, 3, "NOT SEEN", PANEL_W, PAL_DIM);
        text_w(PANEL_X, 5, "", PANEL_W, PAL_UI);
        text_w(PANEL_X, 6, "", PANEL_W, PAL_UI);
        text_w(PANEL_X, 7, "", PANEL_W, PAL_UI);
        text_w(PANEL_X, 8, "", PANEL_W, PAL_UI);
    } else {
        text_w(PANEL_X, 2, sys_name[i], PANEL_W, PAL_GOLD);
        if (p->owner == NO_OWNER) text_w(PANEL_X, 3, "UNOWNED", PANEL_W, PAL_DIM);
        else                      text_w(PANEL_X, 3, race_info[p->owner].name, PANEL_W, cls_pal[cls]);

        fmt_tenths(b, p->pop);
        stat_row(5, "POP", b);
        fmt_u(b, p->bases);
        stat_row(6, "BASES", b);
        fmt_u(b, ships_at(i));
        stat_row(7, "SHIPS", b);
        if (p->owner == NO_OWNER) {
            text_w(PANEL_X, 8, "", PANEL_W, PAL_UI);
        } else {
            fmt_tenths(b, planet_prod(i));
            stat_row(8, "PROD", b);
        }
    }
    if (ord.active && ord.reloc) {
        stat_row(9, "RELOC", (over != NO_SYS && p->owner == g.player) ? "OK" : "-");
    } else if (ord.active) {
        uint8_t eta = over == NO_SYS ? 0 : fleet_eta(ord.fleet, i, ord.cnt);
        if (eta) { fmt_u(b, eta); stat_row(9, "ETA", b); }
        else     stat_row(9, "ETA", "-");
    } else {
        fmt_u(b, g.races[g.player].credits);
        stat_row(9, "CRED", b);
    }
}

static void draw_all(void)
{
    header(ord.active ? (ord.reloc ? "RELOCATE" : "TARGET") : "GALAXY", g.turn);
    hline(0, 1, SCREEN_W);
    put_tile(10, 1, T_TEE_DOWN, PAL_UI);
    vline(10, 2, 14);
    hline(0, 16, SCREEN_W);
    put_tile(10, 16, T_TEE_UP, PAL_UI);
    footer(ord.active ? (ord.reloc ? "+:SEL A:SET B:BACK" : "+:SEL A:SEND B:BACK") : FOOTER_TEXT);

    draw_map();

    hline(PANEL_X, 4, PANEL_W);
    hline(PANEL_X, 10, PANEL_W);
    draw_panel();

    legend_row(11, PAL_GREEN, "YOURS");
    legend_row(12, PAL_BLUE,  "FRIEND");
    legend_row(13, PAL_DIM,   "NEUTRAL");
    legend_row(14, PAL_RED,   "ENEMY");

    cursor_update();
}

static void say(const char *s)
{
    footer(s);
    msg_timer = 90;
}

/* ---- Pop-up menu (window layer) ---------------------------------------------- */

static void draw_menu_items(void)
{
    uint8_t i;
    for (i = 0; i < MENU_COUNT; i++) {
        if (i == menu_sel) {
            win_fill(1, 1 + i, MENU_W - 2, 1, T_BLANK, PAL_HILITE);
            win_text(1, 1 + i, ">", PAL_HILITE);
            win_text(3, 1 + i, menu_items[i], PAL_HILITE);
        } else {
            win_fill(1, 1 + i, MENU_W - 2, 1, T_BLANK, PAL_UI);
            win_text(3, 1 + i, menu_items[i], PAL_UI);
        }
    }
}

static void open_menu(void)
{
    menu_open = 1;
    menu_sel = 0;
    cursor_hide();
    ships_draw();
    win_box(0, 0, MENU_W, MENU_H);
    win_text(2, 0, "MENU", PAL_GOLD);
    win_text(2, MENU_H - 2, "B:CLOSE", PAL_DIM);
    draw_menu_items();
    win_show(SCREEN_W - MENU_W, SCREEN_H - MENU_H);
}

static void close_menu(void)
{
    menu_open = 0;
    win_hide();
    cursor_update();
}

static void do_end_turn(void)
{
    char b[24];
    uint8_t seen[EXPLORED_BYTES];
    memcpy(seen, g.races[g.player].explored, EXPLORED_BYTES);
    footer("PROCESSING");
    if (mp_on) mp_turn(); else game_end_turn();
    header_turn(g.turn);
    if (memcmp(seen, g.races[g.player].explored, EXPLORED_BYTES)) {            /* a scout found something: redraw the map */
        DISPLAY_OFF;
        draw_map();
        DISPLAY_ON;
    }
    draw_panel();
    ships_draw();
    if (opt.autosave && !mp_lost && (!mp_on || link_role == LINK_HOST)) { save_game(); if (mp_on) mp_save(); }
    if (ev_text[0]) {
        say(ev_text);
        return;
    }
    strcpy(b, "TURN ");
    fmt_u(b + 5, g.turn);
    if (opt.autosave && !demo_on) strcat(b, " - SAVED");
    say(b);
}

/* What follows a turn once its battles have been shown: the end screen, the council, an encounter. */
uint8_t turn_followup(void) BANKED
{
    uint8_t r, rivals = 0;
    if (!systems_owned(g.player)) { g.outcome = OC_LOST; return SCR_END; }
    for (r = 0; r < NUM_RACES; r++) if (r != g.player && systems_owned(r)) rivals++;
    if (!rivals && g.win != WIN_DIPLOMACY) { g.outcome = OC_CONQUEST; return SCR_END; }
    if (g.council) return SCR_COUNCIL;
    if (g.enc_kind != ENC_NONE) return SCR_ENCOUNTER;
    return SCR_STAY;
}

static uint8_t after_turn(void)
{
    if (n_battles) { battle_pos = 0; return SCR_BATTLE; }     /* watch this turn's fights first */
    return turn_followup();
}

static uint8_t menu_update(uint8_t pressed)
{
    if (pressed & J_B) { close_menu(); return SCR_STAY; }
    if (pressed & J_UP)   { menu_sel = (uint8_t)((menu_sel + MENU_COUNT - 1) % MENU_COUNT); draw_menu_items(); }
    if (pressed & J_DOWN) { menu_sel = (uint8_t)((menu_sel + 1) % MENU_COUNT); draw_menu_items(); }
    if (pressed & (J_A | J_START)) {
        switch (menu_sel) {
        case 0: close_menu(); return SCR_FLEET;
        case 1: close_menu(); return SCR_COLONIES;
        case 2: close_menu(); return SCR_TECH;
        case 3: close_menu(); return SCR_DESIGN;
        case 4: close_menu(); return SCR_DIPLO;
        case 5: close_menu(); do_end_turn(); return after_turn();
        case 6:
            close_menu();
            if (mp_on && link_role == LINK_GUEST) say("THE HOST SAVES");
            else if (mp_lost) say("LINK LOST: NOT SAVED");
            else { save_game(); if (mp_on) mp_save(); say("GAME SAVED"); }
            break;
        case 7: close_menu(); return SCR_STARMAP;
        case 8: close_menu(); return SCR_TITLE;
        }
    }
    return SCR_STAY;
}

/* ---- Selection: jump to the nearest system in the pressed direction ----------- */

static void move_selection(uint8_t dir)
{
    uint8_t i, pass, best = NO_SYS;
    int8_t cx = (int8_t)sys_x[g.sel];
    int8_t cy = (int8_t)sys_y[g.sel];
    int16_t best_score = 32000;
    static const uint8_t lim[3] = { 2, 4, 100 };     /* how far off-axis a target may be */

    for (pass = 0; pass < 3 && best == NO_SYS; pass++) {
        for (i = 0; i < NUM_SYSTEMS; i++) {
            int8_t dx, dy, prim, orth;
            int16_t score;
            if (i == g.sel) continue;
            dx = (int8_t)sys_x[i] - cx;
            dy = (int8_t)sys_y[i] - cy;
            switch (dir) {
            case J_UP:    prim = -dy; orth = dx; break;
            case J_DOWN:  prim = dy;  orth = dx; break;
            case J_LEFT:  prim = -dx; orth = dy; break;
            default:      prim = dx;  orth = dy; break;   /* J_RIGHT */
            }
            if (orth < 0) orth = -orth;
            if (prim <= 0 || orth > prim * lim[pass]) continue;
            score = prim + orth * 2;
            if (score < best_score) { best_score = score; best = i; }
        }
    }
    if (best != NO_SYS) {
        g.sel = best;
        cur_x = sys_x[best]; cur_y = sys_y[best]; over = best;
        follow_cursor(0);
        cursor_update();
        draw_panel();
    }
}

/* Free cursor: one tile per step in any of 8 directions, anywhere in the galaxy. */
static void move_cursor(uint8_t m)
{
    uint8_t i, nx = cur_x, ny = cur_y;
    if ((m & J_LEFT)  && nx > 0)           nx--;
    if ((m & J_RIGHT) && nx < WORLD_W - 1) nx++;
    if ((m & J_UP)    && ny > 0)           ny--;
    if ((m & J_DOWN)  && ny < WORLD_H - 1) ny++;
    if (nx == cur_x && ny == cur_y) return;
    cur_x = nx; cur_y = ny;
    over = NO_SYS;
    for (i = 0; i < NUM_SYSTEMS; i++) if (sys_x[i] == nx && sys_y[i] == ny) { over = i; g.sel = i; break; }
    follow_cursor(0);
    cursor_update();
    draw_panel();
}

/* ---- Screen interface ----------------------------------------------------------- */

void galaxy_enter(void) BANKED
{
    menu_open = 0;
    msg_timer = 0;
    cur_x = sys_x[g.sel]; cur_y = sys_y[g.sel]; over = g.sel;
    dpad_reset();
    cam_x = clamp_cam(cur_x, VIEW_W / 2, VIEW_W, WORLD_W);
    cam_y = clamp_cam(cur_y, VIEW_H / 2, VIEW_H, WORLD_H);
    draw_all();
}

uint8_t galaxy_update(uint8_t keys, uint8_t pressed) BANKED
{
    if (g.council && !ord.active && !menu_open) return SCR_COUNCIL;                  /* e.g. just loaded a save */
    if (g.enc_kind != ENC_NONE && !ord.active && !menu_open) return SCR_ENCOUNTER;   /* e.g. just loaded a save */

    if (msg_timer && --msg_timer == 0) footer(ord.active ? (ord.reloc ? "+:SEL A:SET B:BACK" : "+:SEL A:SEND B:BACK") : FOOTER_TEXT);

    if (menu_open) return menu_update(pressed);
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
    if ((pressed & J_A) && over == NO_SYS && !menu_open) { say("NO STAR HERE"); return SCR_STAY; }

    if (ord.active && ord.reloc) {                   /* choosing where a planet's new ships go */
        if (pressed & J_B) { ord.active = 0; ord.reloc = 0; g.sel = ord.fleet; return SCR_BUILD; }
        if (pressed & J_A) {
            Planet *src = &g.planets[ord.fleet];
            if (g.sel == ord.fleet) src->reloc = NO_DEST;               /* pick the planet itself to clear it */
            else if (g.planets[g.sel].owner == g.player) src->reloc = g.sel;
            else { say("NOT YOUR SYSTEM"); return SCR_STAY; }
            ord.active = 0;
            ord.reloc = 0;
            g.sel = ord.fleet;
            return SCR_BUILD;
        }
        return SCR_STAY;
    }
    if (ord.active) {
        if (pressed & J_B) { ord.active = 0; return SCR_FLEET; }
        if (pressed & J_A) {
            if (fleet_send(ord.fleet, g.sel, ord.cnt)) {
                ord.active = 0;
                return SCR_FLEET;
            }
            if (ord.active && fleet_eta(ord.fleet, g.sel, ord.cnt) && !fleets_free()) say("FLEETS FULL-SEND ALL");
            else say("CAN'T GO THERE");
        }
        return SCR_STAY;
    }

    if (pressed & J_A) {
        if (EXPLORED(g.sel)) return SCR_PLANET;
        say("NOT SCOUTED YET");
    }
    if (pressed & J_B) open_menu();
    if ((pressed & J_SELECT) && !ord.active) return SCR_STARMAP;
    if (pressed & J_START) { do_end_turn(); return after_turn(); }
    return SCR_STAY;
}
