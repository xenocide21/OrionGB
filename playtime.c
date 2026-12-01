#pragma bank 255
#include <gb/gb.h>
#include "game.h"

/*
 * Play time.  The cartridge (MBC5) has no real-time clock, so time is counted from the display
 * refresh (59.73 frames per second) while a game is being played.  It is kept in its own small
 * save block, so the main save format is unchanged; saves from before this block simply start at 0.
 */

#define PLAY_BASE ((uint8_t *)0xBE00)

/* kept as 16-bit values on purpose: 32-bit maths would pull library routines into the full ROM bank 0 */
static uint8_t blk[4];               /* saved as one block: minutes (lo, hi), seconds, spare */
static uint16_t acc;                 /* fractional seconds, in 1/10000 s */
#define MIN (*(uint16_t *)blk)
#define SEC (blk[2])

void play_reset(void) BANKED
{
    blk[0] = blk[1] = blk[2] = blk[3] = 0; acc = 0;
}

/* Call once per frame with the current screen. Menus, setup, the title and the demo do not count. */
void play_tick(uint8_t screen) BANKED
{
    if (demo_on) return;
    if (screen == SCR_TITLE || screen == SCR_RACE || screen == SCR_MAP || screen == SCR_SETUP ||
        screen == SCR_INTRO || screen == SCR_OPTIONS || screen == SCR_ENDING || screen == SCR_END) return;
    acc += 167;                      /* one frame = about 1/59.8 s */
    if (acc >= 10000) {
        acc -= 10000;
        if (++SEC >= 60) { SEC = 0; MIN++; }
    }
}

uint8_t contempt_get(void) BANKED { return blk[3]; }
void contempt_set(uint8_t c) BANKED { blk[3] = c; }

void play_get(uint16_t *hours, uint8_t *minutes) BANKED
{
    uint16_t m = MIN;
    uint16_t h = 0;
    while (m >= 60) { m -= 60; h++; }              /* no division needed */
    *hours = h;
    *minutes = (uint8_t)m;
}

static uint16_t chk(void)
{
    uint8_t *p = blk;
    uint16_t s = 0x4D1F;
    uint8_t i;
    for (i = 0; i < 4; i++) { s = (uint16_t)((s << 3) | (s >> 13)); s ^= p[i]; s += 0x0123; }
    return s;
}

void play_save(void) BANKED
{
    uint8_t *p = PLAY_BASE;
    uint8_t *q = blk;
    uint16_t c = chk();
    uint8_t i;
    if (demo_on) return;
    ENABLE_RAM;
    SWITCH_RAM(0);
    p[0] = 'P'; p[1] = 'T'; p[2] = 'M'; p[3] = '1';
    p[4] = (uint8_t)(c & 0xFF); p[5] = (uint8_t)(c >> 8);
    for (i = 0; i < 4; i++) p[6 + i] = q[i];
    DISABLE_RAM;
}

void play_load(void) BANKED
{
    uint8_t *p = PLAY_BASE;
    uint8_t *q = blk;
    uint8_t i, ok;
    ENABLE_RAM;
    SWITCH_RAM(0);
    ok = (uint8_t)(p[0] == 'P' && p[1] == 'T' && p[2] == 'M' && p[3] == '1');
    if (ok) for (i = 0; i < 4; i++) q[i] = p[6 + i];
    ok = (uint8_t)(ok && (uint16_t)(p[4] | ((uint16_t)p[5] << 8)) == chk());
    DISABLE_RAM;
    if (!ok) play_reset();
    acc = 0;
}
