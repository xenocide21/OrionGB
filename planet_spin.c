#pragma bank 255
#include <gb/gb.h>
#include "game.h"
#include "gfx.h"
#include "art.h"
#include "planet_spin_data.h"

/* Planets turn on the planet and battle screens: pre-rendered frames (tools/gen_art.py), 16 tiles each,
 * copied 4 tiles per game frame so no single frame spends long in VRAM writes. */

#define SPIN_EVERY 30            /* game frames per rotation step: one turn takes PLANET_FRAMES * 30 / 60 s */

static uint8_t st, frame, pos;

void planet_spin_reset(void) BANKED
{
    st = 0; frame = 0; pos = 255;
}

void planet_spin_tick(uint8_t type) BANKED
{
    uint8_t n;
    const uint8_t *src;
    if (++st >= SPIN_EVERY) {
        st = 0;
        frame = (uint8_t)(frame + 1 == PLANET_FRAMES ? 0 : frame + 1);
        pos = 0;
    }
    if (pos == 255) return;
    src = planet_spin_data + ((uint16_t)(type * PLANET_FRAMES + frame) * 16u) * 16u;
    for (n = 0; n < 4 && pos < 16; n++, pos++) set_bkg_data((uint8_t)(T_ART + pos), 1, src + (uint16_t)pos * 16u);
    if (pos >= 16) pos = 255;
}
