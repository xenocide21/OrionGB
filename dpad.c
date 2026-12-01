#pragma bank 255
#include <gb/gb.h>
#include "game.h"

/*
 * Free-cursor input.  Two D-pad buttons are never pressed on exactly the same frame, so a diagonal
 * used to register as two separate presses.  Here a new press waits 3 frames (about 50 ms) so a second
 * button can join it; the step then goes in the combined direction.  A short tap that is released
 * inside that window still fires (with everything that was held).  Holding repeats.
 */

static uint8_t prev, held, peak, rep;

void dpad_reset(void) BANKED
{
    prev = held = peak = rep = 0;
}

/* Returns the J_UP/J_DOWN/J_LEFT/J_RIGHT bits for a cursor step this frame, or 0. */
uint8_t dpad_step(uint8_t keys) BANKED
{
    uint8_t m = (uint8_t)(keys & (J_UP | J_DOWN | J_LEFT | J_RIGHT));
    uint8_t out = 0;

    if (m) {
        if (!prev) { held = 0; peak = 0; rep = 0; }
        peak |= m;
        if (held < 200) held++;
        if (held == 3) out = m;
        else if (held > 14) {                       /* holding: repeat */
            if (++rep >= 3) { rep = 0; out = m; }
        }
    } else {
        if (prev && held < 3) out = peak;           /* quick tap, released before the window ended */
        held = 0; peak = 0; rep = 0;
    }
    prev = m;
    return out;
}
