#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include "game.h"
#include "gfx.h"
#include "art.h"
#include "saturn_spin_data.h"

/* Title screen: Saturn's rotation frames (see tools/gen_art.py) and the moons' orbits. */

#define T_SATURN (T_LOGO + 24)      /* same tile base as art.c */

/* Copies up to n of the tiles that change from rotation frame `frame`, starting at index pos.
 * Returns the next index, or 255 when the frame is complete. */
uint8_t saturn_spin(uint8_t frame, uint8_t pos, uint8_t n) BANKED
{
    while (n-- && pos < SPIN_TILES) {
        set_bkg_data((uint8_t)(T_SATURN + spin_idx[pos]), 1, &spin_data[((uint16_t)frame * SPIN_TILES + pos) * 16]);
        pos++;
    }
    return pos >= SPIN_TILES ? 255 : pos;
}

/* 64 steps per turn, amplitude 64 */
static const int8_t sintab[64] = {
    0, 6, 12, 19, 24, 30, 36, 41,
    45, 49, 53, 56, 59, 61, 63, 64,
    64, 64, 63, 61, 59, 56, 53, 49,
    45, 41, 36, 30, 24, 19, 12, 6,
    0, -6, -12, -19, -24, -30, -36, -41,
    -45, -49, -53, -56, -59, -61, -63, -64,
    -64, -64, -63, -61, -59, -56, -53, -49,
    -45, -41, -36, -30, -24, -19, -12, -6
};

#define MOONS 4
#define CX 124          /* Saturn's centre on screen, pixels */
#define CY 56
typedef struct { uint8_t r, k; uint16_t speed; uint8_t tile, pal; } Moon;
/* Titan, Rhea, Dione, Tethys: orbit radius, flatness (percent), speed (1/256 step per frame) */
static const Moon moons[MOONS] = {
    { 34, 62, 27, ST_MOON_L, 5 },
    { 28, 44, 41, ST_MOON_M, 6 },
    { 22, 34, 63, ST_MOON_M, 6 },
    { 17, 30, 96, ST_MOON_S, 6 }
};
static uint16_t phase[MOONS];

void moons_init(void) BANKED
{
    static const uint16_t titan[4] = { RGB(14, 8, 2), RGB(27, 17, 6), RGB(31, 26, 14), 0 };
    static const uint16_t ice[4]   = { RGB(10, 10, 13), RGB(21, 22, 26), RGB(30, 31, 31), 0 };
    uint16_t c[4];
    uint8_t i;
    c[0] = 0; c[1] = titan[0]; c[2] = titan[1]; c[3] = titan[2];
    spr_pal_load(5, c);
    c[1] = ice[0]; c[2] = ice[1]; c[3] = ice[2];
    spr_pal_load(6, c);
    phase[0] = 0; phase[1] = (uint16_t)(21u << 8); phase[2] = (uint16_t)(40u << 8); phase[3] = (uint16_t)(9u << 8);
    for (i = 0; i < MOONS; i++) spr_hide((uint8_t)(30 + i));
}

/* Rings are tilted 19 degrees, and the moons orbit in that plane: the half in front of Saturn is
 * drawn over it, the half behind goes behind its body and rings. */
void moons_step(void) BANKED
{
    uint8_t i;
    for (i = 0; i < MOONS; i++) {
        const Moon *m = &moons[i];
        uint8_t a;
        int16_t ex, ey, dx, dy;
        phase[i] += m->speed;
        a = (uint8_t)((phase[i] >> 8) & 63);
        ex = (int16_t)(((int16_t)m->r * sintab[(a + 16) & 63]) >> 6);
        ey = (int16_t)((((int16_t)m->r * m->k / 100) * sintab[a]) >> 6);
        dx = (int16_t)((ex * 242 + ey * 83) >> 8);
        dy = (int16_t)((ey * 242 - ex * 83) >> 8);
        spr_put((uint8_t)(30 + i), (uint8_t)(CX + dx - 4), (uint8_t)(CY + dy - 4), m->tile,
                (uint8_t)(m->pal | (ey > 0 ? 0 : S_BEHIND)));
    }
}
