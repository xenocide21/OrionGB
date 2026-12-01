#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"

/*
 * Civilization rating and contempt.
 * Every empire has a rating: its systems and their development, plus its fleet power.  A player who falls far behind the
 * average rival for long enough builds up CONTEMPT: the galaxy sees an empire that does nothing.
 *   8+   rivals' attitude sinks, no new friendships
 *  20+   treaties lapse and the strongest rival declares war now and then
 *  70+   rivals simply take the player's worlds, one every few turns
 * Doing something (growing, researching, expanding) lowers contempt again, 2 per turn.
 * Works on every difficulty: the bar is 6/8 (easy), 7/8 (normal) or the full average (hard) of the average rival.  The counter is saved with
 * the play-time block (playtime.c), so the main save format is unchanged.
 */

uint16_t civ_rating(uint8_t r) BANKED
{
    uint16_t t = 0, fleet = 0, m;
    uint8_t i, k, n;
    DStat ds;
    for (i = 0; i < NUM_SYSTEMS; i++) {                 /* systems and how developed they are */
        Planet *p = &g.planets[i];
        if (p->owner != r) continue;
        n = 0;
        m = p->mods;
        for (k = 0; k < NUM_MODS; k++) { if (m & 1) n++; m >>= 1; }
        t = (uint16_t)(t + 250 + p->pop + 4 * (uint16_t)p->fact + 20 * (uint16_t)n + 10 * (uint16_t)p->bases);
        if (t > 58000) t = 58000;                       /* (a huge empire must not wrap around) */
    }
    for (i = 0; i < MAX_FLEETS; i++) {                  /* fleet power: what the ships cost to build */
        Fleet *f = &g.fleets[i];
        if (f->owner != r) continue;
        for (k = 0; k < NUM_SHIPS; k++) {
            if (!f->n[k]) continue;
            dstat(r, k, &ds);
            fleet = (uint16_t)(fleet + (uint16_t)f->n[k] * (ds.cost >> 2));
        }
    }
    if (fleet > 4000) fleet = 4000;
    return (uint16_t)(t + fleet);
}

/* 0 = fine, 1 = behind the average rival, 2 = far behind (less than half of it) */
static uint8_t stagnant(void)
{
    uint32_t sum = 0, me;      /* 32 bits: a big empire's rating times 8 times the rival count overflowed 16 bits (v1.5 fix) */
    uint8_t r, n = 0, req = (uint8_t)(6 + opt.difficulty);      /* easy 6/8, normal 7/8, hard 8/8 of the average rival */
    for (r = 0; r < NUM_RACES; r++) {
        if (r == g.player || !systems_owned(r)) continue;
        sum += civ_rating(r) >> 2;
        n++;
    }
    if (!n) return 0;
    me = civ_rating(g.player) >> 2;
    if (me * 2 * n < sum) return 2;
    return (uint8_t)(me * 8 * n < sum * req);
}

static uint8_t strongest_rival(void)
{
    uint8_t r, best = 0xFF;
    uint16_t bv = 0, v;
    for (r = 0; r < NUM_RACES; r++) {
        if (r == g.player || !systems_owned(r)) continue;
        v = civ_rating(r);
        if (v >= bv) { bv = v; best = r; }
    }
    return best;
}

static void say(const char *s)
{
    strcpy(ev_text, s);
}

/* Once per turn, after the rivals have moved. */
void civ_review(void) BANKED
{
    uint8_t c = contempt_get(), r, i, w;
    uint8_t grace = (uint8_t)(opt.difficulty == 0 ? 40 : (opt.difficulty == 1 ? 35 : 30));

    if (demo_on || g.turn < grace || !systems_owned(g.player)) return;
    w = stagnant();
    if (w) { c = (uint8_t)(c + w > 100 ? 100 : c + w); }
    else c = (uint8_t)(c > 2 ? c - 2 : 0);
    contempt_set(c);

    if (c == 8) say("RIVALS SCORN YOU");
    if (c >= 8) {
        for (r = 0; r < NUM_RACES; r++) {
            RaceState *rs = &g.races[r];
            if (r == g.player || !systems_owned(r) || !((g.met >> r) & 1)) continue;
            if (c >= 20 && rs->rel >= REL_PEACE) rs->rel = REL_NEUTRAL;    /* treaties lapse */
            if (rs->attitude > 40 && (g.turn & 1)) att_add(r, -1);
            if (c >= 20 && rs->attitude > 45) rs->attitude = 45;
        }
    }
    if (c >= 20 && (g.turn % 8) == 0) {                                   /* the strongest rival strikes */
        r = strongest_rival();
        if (r != 0xFF && g.races[r].rel != REL_WAR) {
            g.met = (uint8_t)(g.met | (1 << r));
            g.races[r].rel = REL_WAR;
            g.races[r].attitude = 15;
            if (g.enc_kind == ENC_NONE) { g.enc_race = r; g.enc_kind = ENC_WAR; }
            say("USELESS: WAR!");
        }
    }
    if (c >= 70 && (g.turn % 5) == 0) {                                   /* they simply take your worlds */
        r = strongest_rival();
        w = 0xFF;
        for (i = 0; i < NUM_SYSTEMS; i++) {
            if (g.planets[i].owner != g.player) continue;
            if (w == 0xFF || g.planets[i].pop < g.planets[w].pop) w = i;
        }
        if (r != 0xFF && w != 0xFF) {
            g.planets[w].owner = r;
            g.planets[w].reloc = NO_DEST;
            g.stats.planets_lost++;
            strcpy(ev_text, "ANNEXED ");
            strncat(ev_text, sys_name[w], 12);
        }
    }
}
