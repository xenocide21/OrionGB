#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * The galactic council meets every COUNCIL_EVERY turns and elects a Supreme Leader.
 * The AI votes are shown first; you cast yours. If every empire votes for the same one,
 * that empire wins. Vote for someone else to keep the game going.
 */

static uint8_t cand[NUM_RACES], ncand;       /* cand[0] = you, then living rivals */
static uint8_t sel, done;

static void who(char *b, uint8_t voter, uint8_t target)
{
    if (target == g.player) strcpy(b, "YOU");
    else if (target == voter) strcpy(b, "SELF");
    else strcpy(b, race_info[target].name);
}

static void draw_votes(void)
{
    uint8_t i, y = 3;
    char b[12];
    for (i = 1; i < ncand; i++) {
        text(1, y, race_info[cand[i]].name, PAL_UI);
        text(10, y, ">", PAL_DIM);
        if (human_peer(cand[i])) { text_w(11, y, "HUMAN", 9, PAL_DIM); y++; continue; }
        who(b, cand[i], council_ai_vote(cand[i]));
        text_w(11, y, b, 9, council_ai_vote(cand[i]) == g.player ? PAL_GREEN : PAL_UI);
        y++;
    }
}

static void draw_cand(uint8_t i)
{
    uint8_t y = (uint8_t)(9 + i);
    uint8_t pal = (i == sel) ? PAL_HILITE : PAL_UI;
    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (i == sel) put_tile(0, y, '>' - 32, pal);
    text(2, y, i == 0 ? "YOURSELF" : race_info[cand[i]].name, pal);
}

static void draw_hint(void)
{
    uint8_t w = mp_on ? 0xFF : council_winner(cand[sel]);
    char b[24];
    if (w == 0xFF) { text_w(0, 16, "NO LEADER YET", 20, PAL_DIM); return; }
    if (w == g.player) strcpy(b, "YOU WOULD RULE ALL!");
    else { strcpy(b, race_info[w].name); strcat(b, " WOULD RULE!"); }
    text_w(0, 16, b, 20, w == g.player ? PAL_GOLD : PAL_RED);
}

void council_enter(void) BANKED
{
    uint8_t r;
    ncand = 1;
    cand[0] = g.player;
    for (r = 0; r < NUM_RACES; r++) if (r != g.player && systems_owned(r)) cand[ncand++] = r;
    g.council = 0;
    done = 0;
    sel = 0;
    header("COUNCIL", g.turn);
    text(1, 2, "SUPREME LEADER VOTE", PAL_GOLD);
    draw_votes();
    text(1, 8, "CAST YOUR VOTE", PAL_DIM);
    for (r = 0; r < ncand; r++) draw_cand(r);
    hline(0, 15, SCREEN_W);
    draw_hint();
    footer(ncand > 1 ? "A:VOTE" : "A:CONTINUE");
}

uint8_t council_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel, w;
    (void)keys;

    if (done) {
        if (pressed & (J_A | J_START)) return g.outcome ? SCR_END : SCR_GALAXY;
        return SCR_STAY;
    }
    if (pressed & J_UP)   sel = (uint8_t)((sel + ncand - 1) % ncand);
    if (pressed & J_DOWN) sel = (uint8_t)((sel + 1) % ncand);
    if (sel != old) { draw_cand(old); draw_cand(sel); draw_hint(); }

    if (pressed & J_A) {
        char b[24];
        if (mp_on) {
            text_w(0, 16, "WAITING FOR PLAYER", 20, PAL_DIM);
            w = mp_council(cand[sel]);
        } else w = council_winner(cand[sel]);
        fill(0, 8, SCREEN_W, 9, T_BLANK, PAL_UI);
        done = 1;
        if (w == 0xFF) {
            text(1, 9, "NO UNANIMOUS CHOICE", PAL_UI);
            text(1, 11, "COUNCIL ADJOURNS.", PAL_DIM);
            text(1, 12, "MEETS AGAIN SOON.", PAL_DIM);
        } else if (w == g.player) {
            g.outcome = OC_COUNCIL_WIN;
            text(1, 9, "UNANIMOUS!", PAL_GOLD);
            text(1, 11, "YOU ARE THE SUPREME", PAL_GOLD);
            text(1, 12, "LEADER OF ALL.", PAL_GOLD);
        } else {
            g.outcome = OC_COUNCIL_LOSS;
            g.enc_a = w;
            strcpy(b, race_info[w].name);
            strcat(b, " IS CHOSEN.");
            text(1, 9, "UNANIMOUS!", PAL_RED);
            text(1, 11, b, PAL_RED);
        }
        footer("A:CONTINUE");
    }
    return SCR_STAY;
}
