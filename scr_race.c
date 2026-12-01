#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "art.h"
#include "music.h"

/* New game: pick your race */

static uint8_t sel;

static void draw_row(uint8_t i)
{
    uint8_t y = (uint8_t)(3 + i);
    if ((mp_taken >> i) & 1) {
        fill(0, y, 12, 1, T_BLANK, PAL_UI);
        text(3, y, race_info[i].name, PAL_DIM);
        if (i == sel) put_tile(1, y, '>' - 32, PAL_DIM);
    } else if (i == sel) {
        fill(0, y, 12, 1, T_BLANK, PAL_HILITE);
        put_tile(1, y, '>' - 32, PAL_HILITE);
        text(3, y, race_info[i].name, PAL_HILITE);
    } else {
        fill(0, y, 12, 1, T_BLANK, PAL_UI);
        text(3, y, race_info[i].name, PAL_UI);
    }
}

static void draw_desc(void)
{
    char b[16];
    char *e;
    theme_use(sel);                    /* the screen takes on the highlighted race's colors */
    art_portrait(14, 3, sel, PAL_BLUE);
    music_play(TRK_RACE(sel));
    strcpy(b, "GROWTH ");
    fmt_u(b + 7, race_info[sel].growth);
    text_w(1, 10, b, 12, PAL_DIM);
    strcpy(b, "PROD ");
    e = fmt_tenths(b + 5, race_info[sel].prod_mult);
    (void)e;
    text_w(1, 11, b, 12, PAL_DIM);
    text_w(0, 13, race_info[sel].desc1, 20, PAL_UI);
    text_w(0, 14, race_info[sel].desc2, 20, PAL_UI);
}

void race_enter(void) BANKED
{
    uint8_t i;
    sel = RACE_TERRAN;
    if (!mp_pending) mp_taken = 0;
    while ((mp_taken >> sel) & 1) sel++;
    header(mp_pending ? "LINK GAME" : "NEW GAME", 0);
    text(1, 1, mp_pending ? (mp_second ? "YOUR PICK (2ND)" : "YOUR PICK (1ST)") : "CHOOSE YOUR RACE", PAL_GOLD);
    for (i = 0; i < NUM_RACES; i++) draw_row(i);
    hline(0, 12, SCREEN_W);
    draw_desc();
    hline(0, 16, SCREEN_W);
    footer(mp_pending ? "A:PICK" : "A:NEXT  B:BACK");
}

uint8_t race_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    (void)keys;

    if (pressed & J_UP)   sel = (uint8_t)((sel + NUM_RACES - 1) % NUM_RACES);
    if (pressed & J_DOWN) sel = (uint8_t)((sel + 1) % NUM_RACES);
    if (sel != old) {
        draw_row(old);
        draw_row(sel);
        draw_desc();
    }

    if ((pressed & J_B) && !mp_pending) return SCR_TITLE;
    if ((pressed & (J_A | J_START)) && !((mp_taken >> sel) & 1)) {
        if (mp_pending) return mp_pick_done(sel);
        ng.race = sel;
        return SCR_MAP;
    }
    return SCR_STAY;
}
