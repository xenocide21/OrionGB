#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* New game, step 2: choose the galaxy map and its size (LEFT/RIGHT). */

static uint8_t sel, size;
static const char *const size_name[NUM_SIZES] = { "<SMALL>", "<MEDIUM>", "<LARGE>", "<HUGE>", "<TINY>" };
static const uint8_t size_order[NUM_SIZES] = { SZ_TINY, SZ_SMALL, SZ_MEDIUM, SZ_LARGE, SZ_HUGE };   /* smallest to biggest on the < > keys */
static uint8_t spos;     /* index into size_order */

static const char *const map_name[NUM_MAPS] = { "LATTICE", "SPIRAL", "RANDOM" };
static const char *const map_d1[NUM_MAPS] = { "BANDS OF FOUR STARS.", "TWO ARMS AND A CORE.", "A NEW GALAXY EACH" };
static const char *const map_d2[NUM_MAPS] = { "THE ORIGINAL LAYOUT.", "FAR HOMES, TIGHT HUB", "GAME. NO TWO ALIKE." };

#define PV_X 10
#define PV_Y 2
#define PV_W 10
#define PV_H 12

static void draw_row(uint8_t i)
{
    uint8_t y = (uint8_t)(4 + i * 2);
    uint8_t pal = (i == sel) ? PAL_HILITE : PAL_UI;
    fill(0, y, 9, 1, T_BLANK, pal);
    if (i == sel) put_tile(0, y, '>' - 32, pal);
    text(2, y, map_name[i], pal);
}

static void draw_preview(void)
{
    uint8_t i, h;
    fill(PV_X, PV_Y, PV_W, PV_H, T_BLANK, PAL_UI);
    if (sel == MAP_RANDOM) {
        text(11, 6, "NEW EVERY", PAL_DIM);
        text(11, 8, "GAME", PAL_DIM);
        return;
    }
    g.map = sel;
    g.seed = 1;
    g.size = size;
    g.nsys = size_systems[size];
    map_build();
    for (i = 0; i < NUM_SYSTEMS; i++) {
        uint8_t pal = PAL_DIM;
        for (h = 0; h < 4; h++) if (map_home(h) == i) pal = h == 0 ? PAL_GREEN : PAL_RED;
        put_tile((uint8_t)(PV_X + (uint8_t)((uint16_t)sys_x[i] * PV_W / world_w)), (uint8_t)(PV_Y + (uint8_t)((uint16_t)sys_y[i] * PV_H / world_h)), '*' - 32, pal);
    }
}

static void draw_size(void)
{
    char b[12];
    text_w(1, 10, size_name[size], 8, PAL_GOLD);
    fmt_u(b, size_systems[size]);
    strcat(b, " STARS");
    text_w(1, 11, b, 8, PAL_DIM);
}

static void draw_desc(void)
{
    text_w(0, 15, map_d1[sel], 20, PAL_UI);
    text_w(0, 16, map_d2[sel], 20, PAL_UI);
}

void map_enter(void) BANKED
{
    uint8_t i;
    sel = ng.map;
    size = ng.size;
    for (spos = 0; spos < NUM_SIZES - 1 && size_order[spos] != size; spos++) {}
    header("NEW GAME", 0);
    text(1, 2, "MAP", PAL_GOLD);
    for (i = 0; i < NUM_MAPS; i++) draw_row(i);
    draw_size();
    text(1, 12, "YOU", PAL_GREEN);
    text(1, 13, "RIVALS", PAL_RED);
    vline(9, 2, 12);
    draw_preview();
    hline(0, 14, SCREEN_W);
    draw_desc();
    footer("<>:SIZE A:GO B:BACK");
}

uint8_t map_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    (void)keys;
    if (pressed & J_UP)   sel = (uint8_t)((sel + NUM_MAPS - 1) % NUM_MAPS);
    if (pressed & J_DOWN) sel = (uint8_t)((sel + 1) % NUM_MAPS);
    if ((pressed & J_LEFT) && spos > 0) spos--, size = size_order[spos], old = 0xFF;
    if ((pressed & J_RIGHT) && spos < NUM_SIZES - 1) spos++, size = size_order[spos], old = 0xFF;
    if (sel != old) {
        if (old != 0xFF) { draw_row(old); draw_row(sel); }
        draw_size();
        draw_preview();
        draw_desc();
    }
    if (pressed & J_B) return SCR_RACE;
    if (pressed & (J_A | J_START)) {
        ng.map = sel;
        ng.size = size;
        return SCR_SETUP;
    }
    return SCR_STAY;
}
