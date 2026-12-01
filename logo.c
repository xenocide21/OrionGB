#pragma bank 255
#include <gb/gb.h>
#include "game.h"
#include "gfx.h"

/* Big title letters (moved out of gfx.c to keep the fixed ROM bank from overflowing). */

/* ---- Big logo letters ----------------------------------------------------
 * Each letter is the font glyph scaled 2x, built into 4 tiles at T_LOGO.
 * Letters supported: O R I N G B   (index = position in LOGO_CHARS)
 */
static const char LOGO_CHARS[] = "ORINGB";

static uint8_t double_bits(uint8_t nibble)     /* 4 bits -> 8 bits, each doubled */
{
    uint8_t out = 0, i;
    for (i = 0; i < 4; i++) {
        if (nibble & (8 >> i)) out |= (uint8_t)(3 << (6 - 2 * i));
    }
    return out;
}

void logo_build(void) BANKED
{
    uint8_t src[16];
    uint8_t dst[64];
    uint8_t k, r, t;

    for (k = 0; k < 6; k++) {
        get_bkg_data((uint8_t)((LOGO_CHARS[k] - 32)), 1, src);
        for (t = 0; t < 64; t++) dst[t] = 0;
        /* tile order: TL, TR, BL, BR */
        for (r = 0; r < 8; r++) {
            uint8_t bits = src[r * 2];              /* low plane = pixels (font ink is color 3) */
            uint8_t row_hi = double_bits(bits >> 4);
            uint8_t row_lo = double_bits(bits & 0x0F);
            uint8_t half = (r < 4) ? 0 : 2;         /* top or bottom tile pair */
            uint8_t drow = (uint8_t)((r & 3) * 2);  /* destination row (two rows per source row) */
            uint8_t j;
            for (j = 0; j < 2; j++) {
                uint8_t o = (uint8_t)((drow + j) * 2);
                dst[(half + 0) * 16 + o] = row_hi;  dst[(half + 0) * 16 + o + 1] = row_hi;
                dst[(half + 1) * 16 + o] = row_lo;  dst[(half + 1) * 16 + o + 1] = row_lo;
            }
        }
        set_bkg_data((uint8_t)(T_LOGO + k * 4), 4, dst);
    }
}

