#pragma bank 255
#include <string.h>
#include "game.h"
#include "demo_data.h"

/*
 * Attract mode (v1.2). Left alone on the title screen, the game loads a saved mid-game position and plays a
 * recorded run of button presses through the real game: the same code, screens, battles and sounds as a
 * normal game. Any real button press ends it. It never touches the player's save (save_game is skipped
 * while demo_on is set).
 *
 * Counting frames needs no clock: the demo timer is just the title screen's idle frames.
 */

static uint16_t pos;        /* byte offset into demo_script */
static uint8_t  remain;     /* frames left in the current script entry */
static uint8_t  held;       /* keys of the current entry */

void demo_begin(void) BANKED
{
    memcpy(&g, demo_game, DEMO_GAME_SIZE);
    if (DEMO_GAME_SIZE != sizeof(Game)) game_widen(OLD_FLEETS);          /* the demo was recorded with fewer fleet slots */
    fx_refresh();
    map_build();
    pos = 0;
    remain = 0;
    held = 0;
    ord.active = 0;
    ord.reloc = 0;
    n_battles = 0;
    ev_text[0] = 0;
}

/* keys for the next frame; sets *done at the end of the script */
uint8_t demo_keys(uint8_t *done) BANKED
{
    if (!remain) {
        held = demo_script[pos];
        remain = demo_script[pos + 1];
        if (!remain) { *done = 1; return 0; }
        pos += 2;
    }
    remain--;
    return held;
}
