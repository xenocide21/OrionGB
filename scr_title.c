#pragma bank 255
#include <gb/gb.h>
#include "game.h"
#include "gfx.h"
#include "art.h"

/* Title screen: NEW GAME / CONTINUE / OPTIONS */

#define MENU_Y0   8
#define MENU_STEP 2

static uint8_t sel;
static uint8_t has_save;
static uint8_t notice;       /* 1 = last CONTINUE failed */
static uint8_t spin_t, spin_frame, spin_pos;   /* Saturn rotation */
#define SPIN_EVERY 20        /* frames between rotation steps (16 steps = one turn) */
#define SPIN_CHUNK 6         /* tiles copied per frame */

static const char *const items[4] = { "NEW GAME", "CONTINUE", "OPTIONS", "LINK PLAY" };

static void draw_item(uint8_t i)
{
    uint8_t y = MENU_Y0 + i * MENU_STEP;
    uint8_t enabled = (i != 1) || has_save;
    uint8_t pal = enabled ? PAL_UI : PAL_DIM;

    if (i == sel) {
        fill(1, y, 10, 1, T_BLANK, PAL_HILITE);
        put_tile(1, y, '>' - 32, PAL_HILITE);
        text(3, y, items[i], PAL_HILITE);
    } else {
        fill(1, y, 10, 1, T_BLANK, PAL_UI);
        text(3, y, items[i], pal);
    }
}

static void draw_dust(void)
{
    uint8_t x, y;
    uint16_t s = 0x5EED;
    for (y = 0; y < SCREEN_H; y++) {
        for (x = 0; x < SCREEN_W; x++) {
            s = (uint16_t)(s * 25173u + 13849u);
            if (y >= 2 && y <= 6 && x <= 10) continue;   /* logo */
            if (y >= 3 && y <= 10 && x >= 11) continue;  /* Saturn */
            if (y >= 8 && y <= 15 && x <= 11) continue;  /* menu */
            if (y >= 16) continue;                       /* text */
            if (((s >> 8) & 0x0F) == 0) put_tile(x, y, ((s >> 4) & 1) ? T_DUST1 : T_DUST2, PAL_UI);
        }
    }
}

void title_enter(void) BANKED
{
    uint8_t i;

    has_save = save_exists();
    sel = has_save ? 1 : 0;
    notice = 0;

    draw_dust();
    logo_build();
    art_saturn(11, 3, PAL_BLUE);
    logo_draw(1, 2, "ORION", PAL_GOLD);
    logo_draw(1, 5, "GB", PAL_UI);

    for (i = 0; i < 4; i++) draw_item(i);
    spin_t = 0; spin_frame = 0; spin_pos = 255;
    moons_init();

    text(0, 16, "UNOFFICIAL FAN GAME", PAL_DIM);
    text(0, 17, VERSION_TXT, PAL_DIM);
}

static uint8_t step(int8_t dir)
{
    uint8_t n = sel;
    do {
        n = (uint8_t)((n + 4 + dir) % 4);
    } while (n == 1 && !has_save);
    return n;
}

uint8_t title_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    (void)keys;

    /* motion: Saturn turns, its moons orbit */
    if (++spin_t >= SPIN_EVERY) { spin_t = 0; spin_frame = (uint8_t)((spin_frame + 1) & 15); spin_pos = 0; }
    if (spin_pos != 255) spin_pos = saturn_spin(spin_frame, spin_pos, SPIN_CHUNK);
    moons_step();

    if (pressed & J_UP)   sel = step(-1);
    if (pressed & J_DOWN) sel = step(1);
    if (sel != old) {
        draw_item(old);
        draw_item(sel);
        if (notice) { text_w(0, 15, "", 20, PAL_UI); notice = 0; }
    }

    if (pressed & (J_A | J_START)) {
        if (sel == 0) { mp_pending = 0; mp_lost = 0; return SCR_RACE; }
        if (sel == 1) {
            if (load_game()) { mp_on = 0; mp_peer = 0xFF; mp_lost = 0; fx_refresh(); map_build(); return SCR_GALAXY; }
            text(1, 15, "SAVE UNREADABLE", PAL_RED);
            has_save = 0;
            sel = 0;
            draw_item(0);
            draw_item(1);
            notice = 1;
        }
        if (sel == 2) return SCR_OPTIONS;
        if (sel == 3) return SCR_LINK;
    }
    return SCR_STAY;
}
