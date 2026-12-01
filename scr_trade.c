#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "art.h"
#include "music.h"

/*
 * Trade negotiation. You choose one of THEIR technologies you want, then build an offer from
 * credits and any of YOUR technologies they can use. A race asks more when it dislikes you and
 * less when it likes you; an offer under half of what they ask is an insult and costs favour.
 *   UP/DOWN pick a row   LEFT/RIGHT change (their tech, or credits)   A add/remove   START make the offer
 */

#define LIST_Y   11
#define LIST_VIS 5

static uint8_t wants[NUM_TECH], gives[NUM_TECH];
static uint8_t nwant, ngive, wsel;
static uint8_t picked[NUM_TECH];
static uint16_t cr;
static uint8_t cur, top;           /* cur: 0 = their tech, 1 = credits, 2.. = your techs; top: first list row shown */

static void say(const char *s, uint8_t pal)
{
    text_w(0, 16, s, 20, pal);
}

static void say_default(void)
{
    char b[24];
    char *e;
    strcpy(b, "YOU HAVE ");
    e = fmt_u(b + 9, g.races[g.player].credits);
    strcpy(e, " CREDITS");
    say(b, PAL_DIM);
}

static void draw_mood(void)
{
    uint8_t r = g.enc_race;
    text_w(6, 3, rel_name[g.races[r].rel], 14, PAL_UI);
    art_mood(r, g.races[r].attitude);
    text(6, 4, "MOOD", PAL_DIM);
    bar(11, 4, 8, g.races[r].attitude, g.races[r].attitude >= 50 ? PAL_GREEN : PAL_RED);
}

static void draw_want(void)
{
    char nm[20], fx[24];
    uint8_t pal = (cur == 0) ? PAL_HILITE : PAL_UI;
    fill(0, 8, SCREEN_W, 2, T_BLANK, pal);
    if (cur == 0) put_tile(0, 8, '>' - 32, pal);
    if (!nwant) {
        text(2, 8, "NOTHING TO BUY", pal);
        return;
    }
    tech_name(wants[wsel], nm);
    text_w(2, 8, nm, 18, cur == 0 ? PAL_HILITE : PAL_GOLD);
    tech_fx_text(wants[wsel], fx);
    text_w(1, 9, fx, 19, cur == 0 ? PAL_HILITE : PAL_DIM);
}

static void draw_row(uint8_t li)       /* li: 0 = credits, 1.. = your techs */
{
    uint8_t y = (uint8_t)(LIST_Y + li - top);
    uint8_t hi = (cur == li + 1);
    uint8_t pal = hi ? PAL_HILITE : PAL_UI;
    char b[12];
    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (li > ngive) return;
    if (hi) put_tile(0, y, '>' - 32, pal);
    if (li == 0) {
        text(2, y, "CREDITS", pal);
        fmt_u(b, cr);
        text_rw(12, y, b, 7, hi ? PAL_HILITE : PAL_GOLD);
    } else {
        char nm[20];
        uint8_t k = (uint8_t)(li - 1);
        tech_name(gives[k], nm);
        text(2, y, picked[k] ? "X" : "-", picked[k] ? (hi ? PAL_HILITE : PAL_GREEN) : pal);
        fmt_u(b, (uint16_t)(((gives[k] >> 1) & 7) + 1));
        text(3, y, b, hi ? PAL_HILITE : PAL_DIM);
        text_w(4, y, nm, 16, pal);
    }
}

static void draw_list(void)
{
    uint8_t i;
    for (i = 0; i < LIST_VIS; i++) draw_row((uint8_t)(top + i));
}

static void lists(void)
{
    nwant = trade_wants(g.enc_race, wants);
    ngive = trade_gives(g.enc_race, gives);
    memset(picked, 0, sizeof picked);
    if (wsel >= nwant) wsel = 0;
    if (cr > g.races[g.player].credits) cr = g.races[g.player].credits;
}

static void focus(uint8_t old)
{
    if (cur >= 1) {                                   /* keep the list row in view */
        uint8_t li = (uint8_t)(cur - 1);
        uint8_t ot = top;
        if (li < top) top = li;
        if (li >= top + LIST_VIS) top = (uint8_t)(li - LIST_VIS + 1);
        if (top != ot) { draw_list(); draw_want(); return; }
    }
    if (old == 0) draw_want();
    else draw_row((uint8_t)(old - 1));
    if (cur == 0) draw_want();
    else draw_row((uint8_t)(cur - 1));
}

void trade_enter(void) BANKED
{
    uint8_t r = g.enc_race;
    cur = 0;
    top = 0;
    wsel = 0;
    cr = 0;
    lists();
    music_play(TRK_RACE(r));
    header("TRADE", g.turn);
    theme_use(r);                      /* their colors for the whole screen */
    art_portrait(1, 2, r, PAL_BLUE);
    text(6, 2, race_info[r].name, PAL_GOLD);
    draw_mood();
    hline(0, 7, SCREEN_W);
    draw_want();
    hline(0, 10, SCREEN_W);
    draw_list();
    say_default();
    footer("A:ADD START:DEAL");
}

static void deal(void)
{
    uint8_t offer[NUM_TECH], n = 0, i, res;
    if (!nwant) { say("NOTHING TO BUY.", PAL_DIM); return; }
    for (i = 0; i < ngive; i++) if (picked[i]) offer[n++] = gives[i];
    if (human_peer(g.enc_race)) {                  /* a proposal for the other player: answered next turn */
        if (ho_out.kind) { say("ONE OFFER A TURN.", PAL_DIM); return; }
        if (!n && !cr) { say("YOU OFFER NOTHING.", PAL_DIM); return; }
        if (n > 4) { say("AT MOST 4 TECHS.", PAL_GOLD); return; }
        ho_out.kind = HO_TRADE; ho_out.ask = wants[wsel]; ho_out.cr = cr;
        for (i = 0; i < 4; i++) ho_out.give[i] = (i < n) ? offer[i] : 0xFF;
        say("OFFER SENT.", PAL_GREEN);
        return;
    }
    res = trade_deal(g.enc_race, wants[wsel], offer, n, cr);
    switch (res) {
    case TD_OK:
        lists();
        top = 0;
        draw_want();
        draw_list();
        say("DEAL! THANK YOU.", PAL_GREEN);
        break;
    case TD_LOW:     say("OFFER IS TOO LOW.", PAL_GOLD); break;
    case TD_INSULT:  say("INSULTING! GET OUT.", PAL_RED); break;
    case TD_NOTHING: say("YOU OFFER NOTHING.", PAL_DIM); break;
    case TD_BROKE:   say("NOT ENOUGH CREDITS.", PAL_RED); break;
    case TD_NOTALK:  say("WE WON'T TALK TO YOU", PAL_RED); break;
    default:         say("WE ARE AT WAR!", PAL_RED); break;
    }
    draw_mood();
}

uint8_t trade_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = cur;
    uint8_t total = (uint8_t)(2 + ngive);
    (void)keys;

    if (pressed & J_B) return SCR_DIPLO;
    if ((pressed & J_UP) && cur > 0) cur--;
    if ((pressed & J_DOWN) && cur + 1 < total) cur++;
    if (cur != old) { focus(old); return SCR_STAY; }

    if (pressed & (J_LEFT | J_RIGHT)) {
        int8_t d = (pressed & J_RIGHT) ? 1 : -1;
        if (cur == 0 && nwant > 1) {
            wsel = (uint8_t)((wsel + nwant + d) % nwant);
            draw_want();
        } else if (cur == 1) {
            int16_t v = (int16_t)cr + 5 * d;
            if (v < 0) v = 0;
            if (v > (int16_t)g.races[g.player].credits) v = (int16_t)g.races[g.player].credits;
            cr = (uint16_t)v;
            draw_row(0);
        }
    }
    if (pressed & J_A) {
        if (cur == 0 && nwant > 1) { wsel = (uint8_t)((wsel + 1) % nwant); draw_want(); }
        else if (cur == 1) {
            cr = (uint16_t)(cr + 10);
            if (cr > g.races[g.player].credits) cr = 0;
            draw_row(0);
        } else if (cur >= 2) {
            picked[cur - 2] ^= 1;
            draw_row((uint8_t)(cur - 1));
        }
    }
    if (pressed & J_START) deal();
    return SCR_STAY;
}
