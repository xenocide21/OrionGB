#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "art.h"
#include "music.h"

/* Diplomatic encounter: portrait, mood bar, what they want, and your answer.
 * Triggered from the galaxy screen when g.enc_kind is set (first contact, demands,
 * technology gifts, peace offers, war declarations). Each race has its own music. */

static uint8_t sel;       /* highlighted answer */
static uint8_t nopt;      /* number of answers */
static uint8_t done;      /* 1 = showing the outcome */

static const char *const greet1[NUM_RACES] = {
    "HELLO, NEIGHBOR! WE", "ALERT: NEW LIFEFORM", "SSSO. YOU ARE THE", "WELL MET, TRAVELER.",
    "WE HAVE SCENTED", "FROM THE HEIGHTS WE"
};
static const char *const greet2[NUM_RACES] = {
    "COME IN PEACE.", "STATE YOUR INTENT.", "NEW ONES. SSSMALL.", "MAY YOUR HEARTH BURN",
    "YOU. SPEAK, PREY.", "SEE YOU. SPEAK."
};
static const uint8_t mood_pal[4] = { PAL_RED, PAL_DIM, PAL_BLUE, PAL_GREEN };

static void draw_mood(void)
{
    uint8_t r = g.enc_race;
    text_w(6, 3, rel_name[g.races[r].rel], 14, PAL_UI);
    if (human_peer(r)) { text_w(6, 4, "PLAYER", 14, PAL_DIM); return; }
    art_mood(r, g.races[r].attitude);
    text(6, 4, "MOOD", PAL_DIM);
    bar(11, 4, 8, g.races[r].attitude, g.races[r].attitude >= 50 ? PAL_GREEN : PAL_RED);
}

static void clear_msg(void)
{
    uint8_t y;
    for (y = 8; y < 16; y++) text_w(0, y, "", 20, PAL_UI);
}

static void draw_msg(void)
{
    uint8_t r = g.enc_race;
    char b[24];
    char *e;
    clear_msg();
    switch (g.enc_kind) {
    case ENC_HELLO:
        text(0, 8, greet1[r], PAL_UI);
        text(0, 9, greet2[r], PAL_UI);
        text(0, 11, "SHALL WE TALK?", PAL_DIM);
        break;
    case ENC_DEMAND:
        strcpy(b, race_info[r].name);
        strcat(b, " ENVOY:");
        text(0, 8, b, PAL_GOLD);
        strcpy(b, "PAY ");
        e = fmt_u(b + 4, enc_demand_amount());
        strcpy(e, " CREDITS");
        text(0, 9, b, PAL_RED);
        text(0, 10, "OR FACE OUR WRATH!", PAL_UI);
        strcpy(b, "YOU HAVE ");
        fmt_u(b + 9, g.races[g.player].credits);
        text(0, 12, b, PAL_DIM);
        break;
    case ENC_TECH: {
        uint8_t t = enc_tech_idx(r);
        char fx[24];
        strcpy(b, race_info[r].name);
        strcat(b, " ENVOY:");
        text(0, 8, b, PAL_GOLD);
        text(0, 9, "WE SHARE OUR", PAL_UI);
        text(0, 10, "KNOWLEDGE OF", PAL_UI);
        if (t != 0xFF) {
            tech_name(t, b);
            text(0, 11, b, PAL_GREEN);
            tech_fx_text(t, fx);
            text(0, 12, fx, PAL_DIM);
        }
        break; }
    case ENC_TRADE: {
        strcpy(b, race_info[r].name);
        strcat(b, " ENVOY:");
        text(0, 8, b, PAL_GOLD);
        text(0, 9, "WE WANT YOUR", PAL_UI);
        tech_name(g.enc_a, b);
        text(0, 10, b, PAL_RED);
        text(0, 11, "IN EXCHANGE WE GIVE", PAL_UI);
        if (g.enc_b != 0xFF) { tech_name(g.enc_b, b); text(0, 12, b, PAL_GREEN); }
        else {
            e = fmt_u(b, g.enc_c);
            strcpy(e, " CREDITS");
            text(0, 12, b, PAL_GREEN);
        }
        break; }
    case ENC_PEACE:
        strcpy(b, race_info[r].name);
        strcat(b, " ENVOY:");
        text(0, 8, b, PAL_GOLD);
        text(0, 9, g.races[r].rel == REL_WAR ? "ENOUGH BLOODSHED." : "WE PROPOSE PEACE", PAL_UI);
        text(0, 10, "BETWEEN OUR PEOPLES.", PAL_UI);
        break;
    case ENC_HPEACE:
        strcpy(b, race_info[r].name);
        strcat(b, " PROPOSES");
        text(0, 8, b, PAL_GOLD);
        text(0, 9, g.races[r].rel == REL_WAR ? "AN END TO THE WAR." : "PEACE BETWEEN US.", PAL_UI);
        break;
    case ENC_HTRADE: {
        uint8_t i, n = 0, t = 0xFF;
        strcpy(b, race_info[r].name);
        strcat(b, " OFFERS:");
        text(0, 8, b, PAL_GOLD);
        for (i = 0; i < 4; i++) if (ho_in.give[i] != 0xFF) { if (!n) t = ho_in.give[i]; n++; }
        if (n == 1) { tech_name(t, b); text(0, 9, b, PAL_GREEN); }
        else if (n) { fmt_u(b, n); strcat(b, " TECHNOLOGIES"); text(0, 9, b, PAL_GREEN); }
        if (ho_in.cr) { b[0] = '+'; e = fmt_u(b + 1, ho_in.cr); strcpy(e, " CREDITS"); text(0, 10, b, PAL_GREEN); }
        text(0, 11, "FOR YOUR", PAL_UI);
        tech_name(ho_in.ask, b);
        text(0, 12, b, PAL_RED);
        break; }
    case ENC_HNOTE:
        strcpy(b, race_info[r].name);
        strcat(b, g.enc_a == HN_WAR ? " ENVOY:" : " REPLIES:");
        text(0, 8, b, PAL_GOLD);
        switch (g.enc_a) {
        case HN_PEACE:   text(0, 9, "PEACE IS SIGNED.", PAL_GREEN); break;
        case HN_NOPEACE: text(0, 9, "PEACE REFUSED.", PAL_RED); break;
        case HN_TRADE:   text(0, 9, "THE TRADE IS DONE.", PAL_GREEN); break;
        case HN_NOTRADE: text(0, 9, "TRADE DECLINED.", PAL_RED); break;
        case HN_FAILED:  text(0, 9, "THE TRADE FELL", PAL_RED); text(0, 10, "THROUGH.", PAL_RED); break;
        default:         text(0, 9, "WE ARE AT WAR!", PAL_RED); break;
        }
        break;
    case ENC_SURRENDER:
        strcpy(b, race_info[r].name);
        strcat(b, " ENVOY:");
        text(0, 8, b, PAL_GOLD);
        text(0, 9, "WE CANNOT WIN.", PAL_UI);
        text(0, 10, "WE YIELD. SPARE US", PAL_UI);
        text(0, 11, "AND WE WILL PAY.", PAL_UI);
        break;
    default:   /* ENC_WAR */
        strcpy(b, race_info[r].name);
        strcat(b, " ENVOY:");
        text(0, 8, b, PAL_GOLD);
        text(0, 9, "YOU HAVE PUSHED US", PAL_UI);
        text(0, 10, "TOO FAR.", PAL_UI);
        text(0, 11, "WE ARE AT WAR!", PAL_RED);
        break;
    }
}

static const char *opt_text(uint8_t i)
{
    switch (g.enc_kind) {
    case ENC_HELLO:  return i == 0 ? "PROPOSE PEACE" : "FAREWELL";
    case ENC_DEMAND: return i == 0 ? "PAY TRIBUTE" : "REFUSE";
    case ENC_TECH:   return i == 0 ? "ACCEPT GIFT" : "DECLINE";
    case ENC_PEACE:  return i == 0 ? "ACCEPT" : "REJECT";
    case ENC_TRADE:  return i == 0 ? "ACCEPT TRADE" : "DECLINE";
    case ENC_SURRENDER: return i == 0 ? "ACCEPT SURRENDER" : "FIGHT ON";
    case ENC_HPEACE: return i == 0 ? "ACCEPT" : "REJECT";
    case ENC_HTRADE: return i == 0 ? "ACCEPT TRADE" : "DECLINE";
    case ENC_HNOTE:  return "OK";
    default:         return "SO BE IT";
    }
}

static void draw_opts(void)
{
    uint8_t i;
    for (i = 0; i < 2; i++) {
        uint8_t y = (uint8_t)(14 + i);
        if (i >= nopt) { text_w(0, y, "", 20, PAL_UI); continue; }
        if (i == sel) {
            fill(0, y, 20, 1, T_BLANK, PAL_HILITE);
            put_tile(1, y, '>' - 32, PAL_HILITE);
            text(3, y, opt_text(i), PAL_HILITE);
        } else {
            fill(0, y, 20, 1, T_BLANK, PAL_UI);
            text(3, y, opt_text(i), PAL_UI);
        }
    }
}

void encounter_enter(void) BANKED
{
    uint8_t r = g.enc_race;
    sel = 0;
    done = 0;
    nopt = (g.enc_kind == ENC_WAR || g.enc_kind == ENC_HNOTE) ? 1 : 2;
    music_play(TRK_RACE(r));

    header("ENCOUNTER", g.turn);
    theme_use(r);                      /* their colors for the whole screen */
    art_portrait(1, 2, r, PAL_BLUE);
    text(6, 2, race_info[r].name, PAL_GOLD);
    draw_mood();
    hline(0, 7, SCREEN_W);
    draw_msg();
    hline(0, 13, SCREEN_W);
    draw_opts();
    footer(nopt > 1 ? "+:SELECT  A:CHOOSE" : "A:CONTINUE");
}

static const char *outcome_text(uint8_t out)
{
    switch (out) {
    case OUT_BYE:      return "UNTIL NEXT TIME.";
    case OUT_PEACE:    return "PEACE IS SIGNED.";
    case OUT_NOPEACE:  return "WE DO NOT TRUST YOU.";
    case OUT_PAID:     return "A WISE CHOICE.";
    case OUT_BROKE:    return "YOU CANNOT PAY!";
    case OUT_REFUSED:  return "YOU WILL REGRET IT.";
    case OUT_WAR:      return "THEN IT IS WAR!";
    case OUT_TECH:     return "KNOWLEDGE SHARED.";
    case OUT_DECLINED: return "AS YOU WISH.";
    case OUT_TRADED:   return "A FAIR EXCHANGE.";
    case OUT_SURRENDER: return "THE WAR IS OVER.";
    case OUT_SENT:     return "ANSWER SENT.";
    default:           return "";
    }
}

uint8_t encounter_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel, out;
    (void)keys;

    if (done) {
        if (pressed & (J_A | J_B | J_START)) return SCR_GALAXY;
        return SCR_STAY;
    }
    if (nopt > 1) {
        if (pressed & (J_UP | J_DOWN)) sel = (uint8_t)(1 - sel);
        if (sel != old) draw_opts();
    }
    if (pressed & J_A) {
        if (g.enc_kind >= ENC_HPEACE) {                         /* the other player: the answer goes out with this turn's orders */
            if (g.enc_kind != ENC_HNOTE) ho_reply = (uint8_t)(sel == 0 ? 1 : 2);
            out = (uint8_t)(g.enc_kind == ENC_HNOTE ? OUT_NONE : OUT_SENT);
            g.enc_kind = ENC_NONE;
            return SCR_GALAXY;
        }
        out = enc_resolve(g.enc_kind == ENC_WAR ? 0 : sel);
        if (out == OUT_BROKE) {                                 /* encounter stays open */
            text_w(0, 12, outcome_text(out), 20, PAL_RED);
            return SCR_STAY;
        }
        draw_mood();
        clear_msg();
        text(0, 9, outcome_text(out), out == OUT_WAR || out == OUT_REFUSED || out == OUT_NOPEACE ? PAL_RED : PAL_GREEN);
        done = 1;
        footer("A:CONTINUE");
    }
    return SCR_STAY;
}
