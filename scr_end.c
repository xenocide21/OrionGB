#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "music.h"

/* The game is over: your last colony fell, or no rival has a colony left. */

static uint8_t won;

static void stat_row(uint8_t y, const char *label, uint16_t v)
{
    char b[8];
    fmt_u(b, v);
    text(1, y, label, PAL_UI);
    text_rw(14, y, b, 5, PAL_GOLD);
}

void end_enter(void) BANKED
{
    char b[24];
    uint8_t oc = g.outcome;
    if (oc == OC_NONE) oc = systems_owned(g.player) ? OC_CONQUEST : OC_LOST;     /* older saves */
    won = (uint8_t)(oc == OC_CONQUEST || oc == OC_COUNCIL_WIN);

    header(won ? "VICTORY" : "DEFEAT", 0);
    switch (oc) {
    case OC_CONQUEST:
        text(1, 4, "THE GALAXY IS YOURS", PAL_GOLD);
        text(1, 5, "NO RIVAL REMAINS.", PAL_GOLD);
        break;
    case OC_COUNCIL_WIN:
        text(1, 4, "SUPREME LEADER!", PAL_GOLD);
        text(1, 5, "ALL VOTED FOR YOU.", PAL_GOLD);
        break;
    case OC_COUNCIL_LOSS:
        strcpy(b, race_info[g.enc_a].name);
        strcat(b, " RULES.");
        text(1, 4, b, PAL_RED);
        text(1, 5, "THE COUNCIL SPOKE.", PAL_RED);
        break;
    default:
        text(1, 4, "YOUR EMPIRE", PAL_RED);
        text(1, 5, "HAS FALLEN.", PAL_RED);
        break;
    }
    stat_row(7, "TURNS PLAYED", g.turn);
    stat_row(8, "SYSTEMS HELD", systems_owned(g.player));
    {
        uint16_t h; uint8_t m;
        char *e;
        play_get(&h, &m);
        e = fmt_u(b, h);
        *e++ = 'H'; *e++ = ' ';
        if (m < 10) *e++ = '0';
        e = fmt_u(e, m);
        *e++ = 'M'; *e = 0;
        text(1, 9, "PLAY TIME", PAL_UI);
        text_rw(11, 9, b, 8, PAL_GOLD);
    }
    stat_row(10, "SHIPS KILLED", g.stats.ships_killed);
    stat_row(11, "SHIPS LOST", g.stats.ships_lost);
    stat_row(12, "TROOPS KILLED", g.stats.troops_killed);
    stat_row(13, "TROOPS LOST", g.stats.troops_lost);
    stat_row(14, "PLANETS TAKEN", g.stats.planets_taken);
    stat_row(15, "PLANETS LOST", g.stats.planets_lost);
    {   /* civilization rating and rank among the empires in the game */
        uint16_t me = civ_rating(g.player);
        uint8_t r, rank = 1, n = 0;
        char *q;
        for (r = 0; r < NUM_RACES; r++) {
            if (!((g.inplay >> r) & 1)) continue;
            n++;
            if (r != g.player && civ_rating(r) > me) rank++;
        }
        q = fmt_u(b, (uint16_t)(me >> 2));
        *q++ = ' '; *q++ = '#'; q = fmt_u(q, rank); *q++ = '/'; q = fmt_u(q, n); *q = 0;
        text(1, 16, "RATING", PAL_UI);
        text_rw(11, 16, b, 8, rank == 1 ? PAL_GOLD : PAL_DIM);
    }
    music_play(won ? TRK_FANFARE : TRK_DIRGE);
    erase_save();
    footer("A:TITLE");
}

uint8_t end_update(uint8_t keys, uint8_t pressed) BANKED
{
    (void)keys;
    if (pressed & (J_A | J_START)) return SCR_TITLE;
    return SCR_STAY;
}
