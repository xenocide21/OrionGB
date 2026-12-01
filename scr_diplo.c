#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * Diplomacy: the other empires.
 *   A      = offer peace (accepted if their attitude is 40 or more)
 *   START  = open the trade negotiation
 *   SELECT = declare war
 * Relations decide how their systems are colored on the galaxy map.
 */

#define ROWS (NUM_RACES - 1)
#define PEACE_THRESHOLD 40      /* diplomacy tech lowers it */

static uint8_t sel;                 /* row among the AI races in play */
static uint8_t nrow;                /* rivals in this game */
static uint8_t races[ROWS];         /* race id for each row */
static const uint8_t rel_pal[4] = { PAL_RED, PAL_DIM, PAL_BLUE, PAL_GREEN };

static void draw_row(uint8_t i)
{
    uint8_t y = (uint8_t)(3 + i);
    uint8_t r = races[i];
    uint8_t pal = (i == sel) ? PAL_HILITE : PAL_UI;
    uint8_t rp = (i == sel) ? PAL_HILITE : rel_pal[g.races[r].rel];

    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (i == sel) put_tile(1, y, '>' - 32, pal);
    if (!((g.met >> r) & 1) && !human_peer(r)) {
        text(3, y, "UNKNOWN", i == sel ? PAL_HILITE : PAL_DIM);
        return;
    }
    text(3, y, race_info[r].name, pal);
    text(13, y, rel_name[g.races[r].rel], rp);
}

static void draw_detail(void)
{
    uint8_t r = races[sel], x, k;
    char b[24];

    text_w(0, 13, "", SCREEN_W, PAL_UI);       /* what you know about their quarrels */
    for (k = 0; k < 2 && ((g.met >> r) & 1) && !human_peer(r); k++) {
        for (x = 0; x < NUM_RACES; x++) {
            if (x == r || x == g.player || !((g.met >> x) & 1)) continue;
            if (g.arel[r][x] == (k ? REL_ALLIED : REL_WAR)) {
                strcpy(b, k ? "ALLY OF " : "WAR WITH ");
                strcat(b, race_info[x].name);
                text(1, 13, b, k ? PAL_GREEN : PAL_RED);
                k = 2;
                break;
            }
        }
    }

    if (!((g.met >> r) & 1) && !human_peer(r)) {
        uint8_t y;
        for (y = 10; y < 14; y++) text_w(0, y, "", SCREEN_W, PAL_UI);
        text(1, 10, "NO CONTACT YET.", PAL_DIM);
        text(1, 11, "FIND THEM WITH", PAL_DIM);
        text(1, 12, "SCOUTS.", PAL_DIM);
        return;
    }
    for (x = 10; x < 13; x++) text_w(0, x, "", SCREEN_W, PAL_UI);
    if (human_peer(r)) text(1, 10, "A HUMAN PLAYER", PAL_GOLD);
    else { text(1, 10, "ATTITUDE", PAL_DIM); bar(10, 10, 8, g.races[r].attitude, PAL_BLUE); }
    text(1, 11, "SYSTEMS", PAL_DIM);
    fmt_u(b, systems_owned(r));
    text_w(9, 11, b, 3, PAL_UI);
    text(13, 11, "TECH", PAL_DIM);
    fmt_u(b, tech_count(r));
    text_w(18, 11, b, 2, PAL_UI);
    text(1, 12, "SHIPS", PAL_DIM);
    fmt_u(b, ships_owned(r));
    text_w(9, 12, b, 3, PAL_UI);
}

static void message(const char *s, uint8_t pal)
{
    text_w(1, 15, s, 18, pal);
}

void diplo_enter(void) BANKED
{
    uint8_t i, k = 0;
    for (i = 0; i < NUM_RACES; i++) {
        if (i != g.player && ((g.inplay >> i) & 1)) races[k++] = i;
    }
    nrow = k;
    sel = 0;

    header("DIPLOMACY", g.turn);
    {   /* how the galaxy sees you: see civ.c */
        uint8_t c = contempt_get();
        text(1, 2, "STANDING", PAL_DIM);
        if (c >= 70)      text(10, 2, "DOOMED", PAL_RED);
        else if (c >= 20) text(10, 2, "HUNTED", PAL_RED);
        else if (c >= 8)  text(10, 2, "SCORNED", PAL_GOLD);
        else if (c)       text(10, 2, "SLIPPING", PAL_GOLD);
        else              text(10, 2, "RESPECTED", PAL_GREEN);
        {   char b[24], n[8];                       /* the numbers behind it: your rating (tenths) and your contempt */
            strcpy(b, "SCORE ");
            fmt_u(n, (uint16_t)(civ_rating(g.player) / 10)); strcat(b, n);
            strcat(b, " SCORN ");
            fmt_u(n, c); strcat(b, n);
            text(0, 15, b, PAL_DIM);
        }
    }
    for (i = 0; i < nrow; i++) draw_row(i);
    hline(0, 9, SCREEN_W);
    draw_detail();
    hline(0, 14, SCREEN_W);
    text(1, 16, "A:PEACE START:TRADE", PAL_DIM);
    footer("SEL:WAR  B:BACK");
}

uint8_t diplo_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    RaceState *rs = &g.races[races[sel]];
    (void)keys;

    if (pressed & J_B) return SCR_GALAXY;

    if (pressed & J_UP)   sel = (uint8_t)((sel + nrow - 1) % nrow);
    if (pressed & J_DOWN) sel = (uint8_t)((sel + 1) % nrow);
    if (sel != old) {
        draw_row(old);
        draw_row(sel);
        draw_detail();
        message("", PAL_UI);
        return SCR_STAY;
    }

    if ((pressed & (J_A | J_SELECT | J_START)) && !((g.met >> races[sel]) & 1) && !human_peer(races[sel])) {
        message("NO CONTACT YET.", PAL_DIM);
        return SCR_STAY;
    }
    if (pressed & J_A) {
        if (human_peer(races[sel])) {                 /* offers to the other player go out with this turn's orders */
            if (rs->rel >= REL_PEACE) message("ALREADY AT PEACE.", PAL_DIM);
            else if (ho_out.kind == HO_TRADE) message("ONE OFFER A TURN.", PAL_DIM);
            else { ho_out.kind = HO_PEACE; message("PEACE OFFER SENT.", PAL_GREEN); }
            return SCR_STAY;
        }
        if (rs->rel >= REL_PEACE) {
            message("ALREADY AT PEACE.", PAL_DIM);
        } else if (rs->attitude + 3 * tfx(g.player, FX_DIPLO) >= PEACE_THRESHOLD) {
            rs->rel = REL_PEACE;
            if (rs->attitude < 95) rs->attitude += 5;
            message("PEACE ACCEPTED.", PAL_GREEN);
        } else {
            message("THEY REFUSE.", PAL_RED);
        }
        draw_row(sel);
        draw_detail();
    }
    if (pressed & J_START) {
        if (rs->rel == REL_WAR) { message("WAR: NO TRADING.", PAL_RED); return SCR_STAY; }
        g.enc_race = races[sel];
        return SCR_TRADE;
    }
    if (pressed & J_SELECT) {
        if (human_peer(races[sel])) {
            if (rs->rel == REL_WAR) message("ALREADY AT WAR.", PAL_DIM);
            else { ho_out.kind = HO_WAR; message("WAR AT TURN'S END!", PAL_RED); }
            return SCR_STAY;
        }
        if (rs->rel == REL_WAR) {
            message("ALREADY AT WAR.", PAL_DIM);
        } else {
            rs->rel = REL_WAR;
            rs->attitude = (rs->attitude > 30) ? (uint8_t)(rs->attitude - 30) : 0;
            message("WAR DECLARED!", PAL_RED);
        }
        draw_row(sel);
        draw_detail();
    }
    return SCR_STAY;
}
