#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* New game, step 3: galaxy options. */

enum { R_OPPS, R_RICH, R_WIN, R_GO, ROWS };

static uint8_t sel;
static const char *const rich_name[3] = { "LOW", "NORMAL", "HIGH" };
static const char *const win_name[3] = { "CONQUEST", "DIPLOMACY", "EITHER" };
static const char *const labels[ROWS] = { "RIVALS", "MINERALS", "VICTORY", "START GAME" };
static const char *const win_help[3] = { "DESTROY ALL RIVALS.", "WIN A COUNCIL VOTE.", "CONQUER OR VOTE." };

static uint8_t max_opps(void)     /* crowded small galaxies hold fewer rivals */
{
    uint8_t m = (uint8_t)(ng.size == SZ_TINY ? 2 : (ng.size == SZ_SMALL ? 3 : (ng.size == SZ_MEDIUM ? 4 : 5)));
    return (uint8_t)(mp_pending ? m - 1 : m);          /* a link game already holds two humans */
}

static void value(uint8_t i, char *b)
{
    b[0] = 0;
    switch (i) {
    case R_OPPS: if (mp_pending && !ng.opps) strcpy(b, "NONE"); else fmt_u(b, ng.opps); break;
    case R_RICH: strcpy(b, rich_name[ng.rich]); break;
    case R_WIN:  strcpy(b, win_name[ng.win]); break;
    default: break;
    }
}

static void draw_row(uint8_t i)
{
    uint8_t y = (uint8_t)(4 + i * 2);
    uint8_t pal = (i == sel) ? PAL_HILITE : PAL_UI;
    char b[12];
    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (i == sel) put_tile(0, y, '>' - 32, pal);
    text(2, y, labels[i], i == R_GO && i != sel ? PAL_GOLD : pal);
    value(i, b);
    if (i != R_GO) text_rw(10, y, b, 10, pal);
}

static void draw_help(void)
{
    const char *a = "", *b = "";
    switch (sel) {
    case R_OPPS: if (mp_pending) { a = "COMPUTER RIVALS."; b = "0 = PURE 1 V 1."; } else { a = "HOW MANY RIVAL"; b = "EMPIRES YOU FACE."; } break;
    case R_RICH: a = "HOW OFTEN ULTRA RICH"; b = "WORLDS APPEAR."; break;
    case R_WIN:  a = "HOW THE GAME IS WON:"; b = win_help[ng.win]; break;
    default:     a = "A:START THE GAME."; break;
    }
    text_w(0, 13, a, 20, PAL_DIM);
    text_w(0, 14, b, 20, PAL_DIM);
}

void setup_enter(void) BANKED
{
    uint8_t i;
    header(mp_pending ? "NEW LINK GAME" : "NEW GAME", 0);
    text(1, 2, race_info[ng.race].name, PAL_GOLD);
    text(11, 2, ng.map == MAP_LATTICE ? "LATTICE" : (ng.map == MAP_SPIRAL ? "SPIRAL" : "RANDOM"), PAL_GOLD);
    sel = R_GO;
    if (ng.opps > max_opps()) ng.opps = max_opps();
    if (!mp_pending && ng.opps < 1) ng.opps = 1;           /* (a link game may have left it at 0) */
    for (i = 0; i < ROWS; i++) draw_row(i);
    hline(0, 12, SCREEN_W);
    draw_help();
    footer("+:SET  A:GO  B:BACK");
}

static void change(int8_t d)
{
    switch (sel) {
    case R_OPPS: ng.opps = (uint8_t)(ng.opps + d); if ((int8_t)ng.opps < (mp_pending ? 0 : 1)) ng.opps = (uint8_t)(mp_pending ? 0 : 1); if (ng.opps > max_opps()) ng.opps = max_opps(); break;
    case R_RICH: ng.rich = (uint8_t)((ng.rich + 3 + d) % 3); break;
    case R_WIN:  ng.win = (uint8_t)((ng.win + 3 + d) % 3); break;
    default: return;
    }
    draw_row(sel);
    draw_help();
}

uint8_t setup_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    (void)keys;
    if (pressed & J_UP)   sel = (uint8_t)((sel + ROWS - 1) % ROWS);
    if (pressed & J_DOWN) sel = (uint8_t)((sel + 1) % ROWS);
    if (sel != old) {
        draw_row(old);
        draw_row(sel);
        draw_help();
    }
    if (pressed & J_LEFT)  change(-1);
    if (pressed & J_RIGHT) change(1);
    if (pressed & J_B) return SCR_MAP;
    if ((pressed & J_START) || ((pressed & J_A) && sel == R_GO)) {
        if (mp_pending) {
            if (mp_host_start()) return SCR_GALAXY;
            setup_enter();                      /* cancelled or lost: back to the options */
            return SCR_STAY;
        }
        mp_on = 0; mp_peer = 0xFF;
        game_new(ng.race); play_reset(); return SCR_INTRO;
    }
    if (pressed & J_A) change(1);
    return SCR_STAY;
}
