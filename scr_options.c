#pragma bank 255
#include <gb/gb.h>
#include "game.h"
#include "gfx.h"
#include "music.h"

/* Options: music, sound effects, difficulty, autosave, erase save. */

#define ITEMS 6
enum { O_MUSIC, O_SFX, O_DIFF, O_AUTOSAVE, O_ERASE, O_BACK };

static const char *const labels[ITEMS] = {
    "MUSIC", "SOUND FX", "DIFFICULTY", "AUTOSAVE", "ERASE SAVE", "BACK"
};
static const char *const diff_names[3] = { "EASY", "NORMAL", "HARD" };

static uint8_t sel;
static uint8_t erase_armed;
static uint8_t erased;

static const char *value_of(uint8_t i)
{
    switch (i) {
    case O_MUSIC:    return opt.music ? "ON" : "OFF";
    case O_SFX:      return opt.sfx ? "ON" : "OFF";
    case O_DIFF:     return diff_names[opt.difficulty];
    case O_AUTOSAVE: return opt.autosave ? "ON" : "OFF";
    case O_ERASE:    return erase_armed ? "SURE?" : (erased ? "DONE" : "");
    default:         return "";
    }
}

static void draw_row(uint8_t i)
{
    uint8_t y = 3 + i * 2;
    uint8_t pal = (i == sel) ? PAL_HILITE : PAL_UI;
    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (i == sel) put_tile(0, y, '>' - 32, pal);
    text(2, y, labels[i], pal);
    text_rw(13, y, value_of(i), 6, pal);
}

void options_enter(void) BANKED
{
    uint8_t i;
    sel = 0;
    erase_armed = 0;
    erased = 0;

    header("OPTIONS", 0);
    for (i = 0; i < ITEMS; i++) draw_row(i);
    footer("A:CHANGE  B:BACK");
}

static uint8_t change(int8_t dir)
{
    switch (sel) {
    case O_MUSIC:    opt.music ^= 1; music_enable(opt.music); break;
    case O_SFX:      opt.sfx ^= 1; sfx_enable(opt.sfx); if (opt.sfx) sfx(SFX_ROUND); break;
    case O_DIFF:     opt.difficulty = (uint8_t)((opt.difficulty + (dir < 0 ? 2 : 1)) % 3); break;
    case O_AUTOSAVE: opt.autosave ^= 1; break;
    case O_ERASE:
        if (dir == 0) {
            if (erase_armed) { erase_save(); erase_armed = 0; erased = 1; }
            else             { erase_armed = 1; }
        }
        break;
    case O_BACK:
        if (dir == 0) { options_save(); return SCR_TITLE; }
        break;
    }
    draw_row(sel);
    return SCR_STAY;
}

uint8_t options_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    (void)keys;

    if (pressed & J_B) { options_save(); return SCR_TITLE; }

    if (pressed & J_UP)   sel = (uint8_t)((sel + ITEMS - 1) % ITEMS);
    if (pressed & J_DOWN) sel = (uint8_t)((sel + 1) % ITEMS);
    if (sel != old) {
        uint8_t was_armed = erase_armed;
        erase_armed = 0;
        erased = 0;
        draw_row(old);
        draw_row(sel);
        (void)was_armed;
        return SCR_STAY;
    }

    if (pressed & J_LEFT)  return change(-1);
    if (pressed & J_RIGHT) return change(1);
    if (pressed & J_A)     return change(0);
    return SCR_STAY;
}
