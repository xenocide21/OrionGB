#pragma bank 255
#include <string.h>
#include "game.h"

/* AI empires and diplomatic encounters.
 *
 * Each AI race, every turn:
 *   - scouts head for the nearest system it has not seen,
 *   - colonizers settle the best free system it knows about,
 *   - planets pick what to build (rethought only when something finishes),
 *   - research rotates to its weakest tree,
 *   - at war (with the player or another AI) it masses warships, attacks when strong enough,
 *     and lands loaded transports once the defenses are down.
 * AIs also have relations with each other (ai_diplo): races carry old grudges, neighbours rub
 * each other the wrong way, allies are dragged into each other's wars. */

#define ARMED(f) ((uint8_t)((f)->n[0] + (f)->n[1] + (f)->n[2]))

static uint8_t alive;                       /* empires that still own a system (refreshed every turn) */
static uint8_t war_now;                     /* cached warring() of the empire being run */
static int16_t income_now;                  /* cached credits_income() of the empire being run */

static uint8_t warring(uint8_t r)           /* at war with anybody? */
{
    uint8_t x;
    for (x = 0; x < NUM_RACES; x++)
        if (x != r && ((alive >> x) & 1) && at_war(r, x)) return 1;
    return 0;
}

static uint8_t seen_by(uint8_t r, uint8_t s)
{
    return (uint8_t)(EXPLORED_BY(r, s) != 0);
}

static uint8_t claimed(uint8_t r, uint8_t s)
{
    uint8_t i;
    for (i = 0; i < MAX_FLEETS; i++) {
        if (g.fleets[i].owner == r && g.fleets[i].dest == s) return 1;
    }
    return 0;
}

static uint8_t nearest_unexplored(uint8_t r, uint8_t from)
{
    uint8_t s, best = NO_SYS, bd = 255, d;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (seen_by(r, s) || claimed(r, s)) continue;
        d = sys_dist(from, s);
        if (d < bd) { bd = d; best = s; }
    }
    return best;
}

static uint8_t best_colony_target(uint8_t r, uint8_t from)
{
    uint8_t s, best = NO_SYS;
    int16_t bs = -32000, score;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (!seen_by(r, s) || g.planets[s].owner != NO_OWNER || claimed(r, s)) continue;
        if (colony_need_tech(r, g.planets[s].type) != 0xFF) continue;      /* not yet able to live there */
        score = (int16_t)((uint16_t)g.planets[s].max_pop * planet_habit(s) / 200) - (int16_t)sys_dist(from, s) * 3;
        if (score > bs) { bs = score; best = s; }
    }
    return best;
}

static uint16_t fleet_power(const Fleet *f)
{
    uint8_t t;
    uint32_t p = 0;
    DStat ds;
    for (t = 0; t < NUM_SHIPS; t++) {
        if (!f->n[t]) continue;
        dstat(f->owner, t, &ds);
        p += (uint32_t)f->n[t] * ds.power;
    }
    p = p * (50 + f->ammo / 2) / 100;                         /* empty magazines weaken a fleet */
    return (p > 60000) ? 60000 : (uint16_t)p;
}

static uint16_t defense_power(uint8_t sys, uint8_t owner)
{
    uint8_t i;
    uint8_t tier = g.races[owner].tier[CAT_SHIPS];
    uint16_t p = (uint16_t)(g.planets[sys].owner == owner ? g.planets[sys].bases * (BASE_ATK + tier) * (BASE_HP + tier) : 0);
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == owner && f->loc == sys && f->dest == NO_DEST) p = (uint16_t)(p + fleet_power(f));
    }
    return p;
}

static uint8_t nearest_own_planet(uint8_t r, uint8_t from)
{
    uint8_t s, best = NO_SYS, bd = 255, d;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (g.planets[s].owner != r) continue;
        d = sys_dist(from, s);
        if (d < bd) { bd = d; best = s; }
    }
    return best;
}

static void send_one(uint8_t fi, uint8_t type, uint8_t dest)
{
    uint8_t cnt[NUM_SHIPS];
    memset(cnt, 0, sizeof cnt);
    cnt[type] = 1;
    fleet_send(fi, dest, cnt);
}

/* ---- Fleets ------------------------------------------------------------------------------ */

static void ai_fleets(uint8_t r)
{
    uint8_t i, t;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != r || f->dest != NO_DEST) continue;

        if (f->n[SH_COLONIZER] && g.planets[f->loc].owner == NO_OWNER) {
            do_colonize(i);
            if (f->owner != r) continue;
        }
        if (f->n[SH_SCOUT]) {
            t = nearest_unexplored(r, f->loc);
            if (t != NO_SYS) send_one(i, SH_SCOUT, t);
            if (f->owner != r || f->dest != NO_DEST) continue;
        }
        if (f->n[SH_COLONIZER]) {
            t = best_colony_target(r, f->loc);
            if (t != NO_SYS && t != f->loc) send_one(i, SH_COLONIZER, t);
        }
    }
}

static uint16_t troops_needed(uint8_t tgt)
{
    uint8_t owner = g.planets[tgt].owner;
    uint16_t def = (uint16_t)((g.planets[tgt].pop / 2) * (owner == RACE_URSARI ? 15 : 10) / 10);
    return (uint16_t)(def + def / 4 + 5);
}

static uint16_t cargo_troops(const Fleet *f, uint8_t r)
{
    return (uint16_t)((uint16_t)f->cargo * (r == RACE_URSARI ? 15 : 10) / 10);
}

/* how many transports it takes to beat the weakest player planet we know of */
static uint8_t transports_wanted(uint8_t r)
{
    uint8_t s, n = 10;
    uint16_t need, per = (uint16_t)(r == RACE_URSARI ? 15 : 10), t;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (!at_war(r, g.planets[s].owner) || !seen_by(r, s)) continue;
        need = troops_needed(s);
        t = (uint16_t)((need + per - 1) / per + 1);
        if (t < n) n = (uint8_t)t;
    }
    return n;
}

/* ---- War ---------------------------------------------------------------------------------- */

static void ai_war(uint8_t r)
{
    uint8_t i, s, best = 0xFF, tgt = NO_SYS, bd = 255, d;
    uint16_t bp = 0, p, def;
    uint8_t thr;
    uint8_t cnt[NUM_SHIPS];
    Fleet *f;

    for (i = 0; i < MAX_FLEETS; i++) {
        f = &g.fleets[i];
        if (f->owner != r || f->dest != NO_DEST) continue;
        if (f->n[SH_TRANSPORT] && g.planets[f->loc].owner == r) pop_load(i);       /* fill up at home */
        if (f->cargo && can_invade(i)) do_invade(i);
    }
    if (!war_now) return;

    /* strongest warfleet sitting at one of our planets */
    for (i = 0; i < MAX_FLEETS; i++) {
        f = &g.fleets[i];
        if (f->owner != r || f->dest != NO_DEST || g.planets[f->loc].owner != r) continue;
        p = fleet_power(f);
        if (p > bp) { bp = p; best = i; }
    }
    if (best == 0xFF) return;
    f = &g.fleets[best];

    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (!at_war(r, g.planets[s].owner) || !seen_by(r, s)) continue;
        d = sys_dist(f->loc, s);
        if (d < bd) { bd = d; tgt = s; }
    }
    if (tgt == NO_SYS) return;
    def = defense_power(tgt, g.planets[tgt].owner);
    thr = (uint8_t)(opt.difficulty == 0 ? 20 : (opt.difficulty == 1 ? 13 : 9));
    if ((uint32_t)bp * 10 >= (uint32_t)def * thr && cargo_troops(f, r) >= troops_needed(tgt)) {
        memset(cnt, 0, sizeof cnt);
        for (i = 0; i < 3; i++) cnt[i] = f->n[i];
        cnt[SH_TRANSPORT] = f->n[SH_TRANSPORT];
        fleet_send(best, tgt, cnt);
    }
}

/* At war, warships and transports gather at the capital (most populated planet) before launching. */
static void ai_muster(uint8_t r)
{
    uint8_t s, cap = NO_SYS, i, t;
    uint16_t bp = 0;
    uint8_t cnt[NUM_SHIPS];
    if (!war_now) return;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (g.planets[s].owner == r && g.planets[s].pop >= bp) { bp = g.planets[s].pop; cap = s; }
    }
    if (cap == NO_SYS) return;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != r || f->dest != NO_DEST || f->loc == cap || g.planets[f->loc].owner != r) continue;
        if (!ARMED(f) && !f->n[SH_TRANSPORT]) continue;
        memset(cnt, 0, sizeof cnt);
        for (t = 0; t < 3; t++) cnt[t] = f->n[t];
        cnt[SH_TRANSPORT] = f->n[SH_TRANSPORT];
        fleet_send(i, cap, cnt);
    }
}

/* a fleet that has shot away its ammunition flies home to a shipyard to restock */
static void ai_resupply(uint8_t r)
{
    uint8_t i, s, best, bd, d, j;
    uint8_t cnt[NUM_SHIPS];
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != r || f->dest != NO_DEST || f->ammo >= 25 || !ARMED(f)) continue;
        if (g.planets[f->loc].owner == r && mod_on(f->loc, MOD_SHIPYARD)) continue;
        best = NO_SYS; bd = 255;
        for (s = 0; s < NUM_SYSTEMS; s++) {
            if (g.planets[s].owner != r || !mod_on(s, MOD_SHIPYARD)) continue;
            d = sys_dist(f->loc, s);
            if (d < bd) { bd = d; best = s; }
        }
        if (best == NO_SYS) continue;
        for (j = 0; j < NUM_SHIPS; j++) cnt[j] = f->n[j];
        fleet_send(i, best, cnt);
    }
}

/* idle warfleets with nothing left to fight go home */
static void ai_recall(uint8_t r)
{
    uint8_t i, home, j;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        uint8_t busy = 0;
        uint8_t cnt[NUM_SHIPS];
        if (f->owner != r || f->dest != NO_DEST || !ARMED(f)) continue;
        if (g.planets[f->loc].owner == r) continue;
        if (f->cargo && can_invade(i)) continue;
        if (at_war(r, g.planets[f->loc].owner)) busy = 1;   /* still sieging */
        for (j = 0; j < MAX_FLEETS; j++) {
            Fleet *e = &g.fleets[j];
            if (e->loc == f->loc && e->dest == NO_DEST && at_war(r, e->owner)) busy = 1;
        }
        if (busy) continue;
        home = nearest_own_planet(r, f->loc);
        if (home == NO_SYS) continue;
        for (j = 0; j < NUM_SHIPS; j++) cnt[j] = f->n[j];
        fleet_send(i, home, cnt);
    }
}

/* ---- Production ---------------------------------------------------------------------------- */

/* ratio bar profiles: SHIP DEF IND ECO TECH */
static const uint8_t prof[5][NUM_SL] = {
    { 45, 10, 25,  5, 15 },   /* shipyard, at war */
    { 55,  5, 25,  5, 10 },   /* shipyard, expanding */
    { 25, 10, 35, 10, 20 },   /* shipyard, peacetime */
    {  0, 10, 45, 10, 35 },   /* colony without a shipyard */
    {  5, 10, 40, 10, 35 }    /* shipyard, fleet big enough */
};

static uint8_t warship_for(uint8_t sys, uint8_t r)
{
    uint8_t ts = g.races[r].tier[CAT_SHIPS];
    uint8_t k = (uint8_t)((g.turn + sys) % 3);
    if (ts >= 3 && k != 0) return SH_CRUISER;
    if (ts >= 1 && k != 1) return SH_DESTROYER;
    return SH_FIGHTER;
}

static uint8_t pick_ship(uint8_t sys, uint8_t r)
{
    Planet *p = &g.planets[sys];
    uint8_t i, n_scout = 0, n_col = 0, n_trans = 0, armed = 0;
    uint8_t unexplored = 0, targets = 0, want;
    uint8_t war = war_now;

    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != r) continue;
        n_scout = (uint8_t)(n_scout + f->n[SH_SCOUT]);
        n_col = (uint8_t)(n_col + f->n[SH_COLONIZER]);
        n_trans = (uint8_t)(n_trans + f->n[SH_TRANSPORT]);
        armed = (uint8_t)(armed + ARMED(f));
    }
    for (i = 0; i < NUM_SYSTEMS; i++) {
        Planet *q = &g.planets[i];
        if (q->owner == r && i != sys && (q->mods & 1) && q->sl[SL_SHIP] > 0) {   /* ships already in the pipeline */
            if (q->ship == SH_SCOUT) n_scout++;
            else if (q->ship == SH_COLONIZER) n_col++;
            else if (q->ship == SH_TRANSPORT) n_trans++;
            else if (q->ship <= SH_CRUISER) armed++;
        }
        if (!seen_by(r, i)) unexplored++;
        else if (q->owner == NO_OWNER && !claimed(r, i)) targets++;
    }
    want = (uint8_t)(3 + g.turn / 25 + opt.difficulty * 2 + (war ? 4 : 0));

    if (n_scout < 2 && unexplored) return SH_SCOUT;
    if (targets > n_col && n_col < 2 && p->pop >= 30 &&
        systems_owned(r) < 2 + g.turn / 30 + opt.difficulty) return SH_COLONIZER;   /* paced expansion */
    if (war && n_trans < transports_wanted(r) && armed >= 4 && p->pop >= 40) return SH_TRANSPORT;
    if (!war && armed >= want) return 0xFF;                     /* enough warships: invest elsewhere */
    return warship_for(sys, r);
}

static void shift(Planet *p, uint8_t from, uint8_t to, uint8_t amt)
{
    if (amt > p->sl[from]) amt = p->sl[from];
    p->sl[from] = (uint8_t)(p->sl[from] - amt);
    p->sl[to] = (uint8_t)(p->sl[to] + amt);
}

/* modules in the order an AI wants them */
static const uint8_t mod_pref[] = {
    MOD_BIODOME, MOD_HYDRO, MOD_BANK, MOD_ROBO, MOD_RECYCLE, MOD_CLONE, MOD_ATMOS, MOD_SOIL,
    MOD_LAB, MOD_SHIPYARD, MOD_STOCK, MOD_DIPLO, MOD_SCANNER, MOD_SHIELD
};

static uint8_t want_module(uint8_t sys, uint8_t r)
{
    Planet *p = &g.planets[sys];
    uint8_t k, m, yards = 0, i;
    if (p->pop < 20) return NO_MOD;
    for (i = 0; i < NUM_SYSTEMS; i++) if (g.planets[i].owner == r && (g.planets[i].mods & 1)) yards++;
    for (k = 0; k < sizeof mod_pref; k++) {
        m = mod_pref[k];
        if (!mod_can_build(sys, m)) continue;
        if (income_now <= (int16_t)mod_upkeep(m)) continue;               /* could not afford the upkeep */
        if (m == MOD_SHIPYARD && (p->pop < 50 || yards >= 1 + systems_owned(r) / 3)) continue;
        if (m == MOD_RECYCLE && p->fact < 10) continue;
        if (m == MOD_ATMOS && p->type == PT_TERRAN) continue;
        if (m == MOD_SOIL && !mod_on(sys, MOD_ATMOS) && p->type != PT_TERRAN) continue;
        if (m == MOD_SHIELD && !war_now) continue;
        if (m == MOD_DIPLO && war_now) continue;
        return m;
    }
    return NO_MOD;
}

static void ai_planet(uint8_t sys, uint8_t r)
{
    Planet *p = &g.planets[sys];
    uint8_t yard = (uint8_t)(p->mods & 1), pr, k, m;
    uint8_t war = war_now;

    if (yard) {
        uint8_t sh = pick_ship(sys, r);
        if (sh == 0xFF) pr = 4;
        else {
            p->ship = sh;
            pr = (sh == SH_SCOUT || sh == SH_COLONIZER) ? 1 : (war ? 0 : 2);
        }
    } else {
        pr = 3;
    }
    for (k = 0; k < NUM_SL; k++) p->sl[k] = prof[pr][k];
    p->lock = 0;

    if (p->mod_build == NO_MOD) {
        m = want_module(sys, r);
        if (m != NO_MOD) mod_start(sys, m);
    }
    if (p->fact >= fact_max(sys)) {                        /* factories full: overflow feeds modules, else research */
        if (p->mod_build != NO_MOD) { if (p->sl[SL_IND] < 30) shift(p, SL_TECH, SL_IND, (uint8_t)(30 - p->sl[SL_IND])); }
        else shift(p, SL_IND, SL_TECH, (uint8_t)(p->sl[SL_IND] - 5));
    }
    if (p->flags & (PF_STARVE | PF_IMPORT)) shift(p, yard ? SL_SHIP : SL_TECH, SL_ECO, 15);
    if (p->waste > 20) shift(p, SL_IND, SL_ECO, 10);
}

static void ai_production(uint8_t r)
{
    uint8_t s;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        Planet *p = &g.planets[s];
        if (p->owner != r) continue;
        if (!p->rethink && (((uint8_t)g.turn + s) % 6) != 0) continue;
        p->rethink = 0;
        ai_planet(s, r);
    }
}

/* Research: pick the next tech when idle. Races lean toward different categories and options,
 * so they end up holding different halves of the tree (which is what makes trading worthwhile). */
static const uint8_t cat_pref[NUM_RACES][NUM_CATS] = {
    { CAT_PLANET, CAT_COMPUTER, CAT_CONSTRUCT, CAT_SHIPS },
    { CAT_CONSTRUCT, CAT_COMPUTER, CAT_SHIPS, CAT_PLANET },
    { CAT_SHIPS, CAT_PLANET, CAT_CONSTRUCT, CAT_COMPUTER },
    { CAT_CONSTRUCT, CAT_SHIPS, CAT_PLANET, CAT_COMPUTER },
    { CAT_SHIPS, CAT_CONSTRUCT, CAT_PLANET, CAT_COMPUTER },
    { CAT_COMPUTER, CAT_SHIPS, CAT_PLANET, CAT_CONSTRUCT }
};

static void ai_tech(uint8_t r)
{
    RaceState *rs = &g.races[r];
    uint8_t k, c, best = 0xFF, lo = 255;
    if (rs->rcat != 0xFF) return;
    for (k = 0; k < NUM_CATS; k++) {
        c = cat_pref[r][k];
        if (rs->tier[c] >= TIERS) continue;
        if (war_now && c == CAT_SHIPS && rs->tier[c] <= rs->tier[CAT_CONSTRUCT] + 1) { best = c; break; }
        if (rs->tier[c] < lo) { lo = rs->tier[c]; best = c; }       /* keep the categories level; ties go to the favourite */
    }
    if (best == 0xFF) return;
    {   uint8_t opt = (uint8_t)((r * 3 + best * 5 + rs->tier[best]) & 1);
        if (best == CAT_PLANET && (rs->tier[best] == 0 || rs->tier[best] == 1 || rs->tier[best] == 3)) opt = 0;   /* the settling techs */
        tech_set_target(r, best, opt);
    }
}

/* ---- Rival against rival ----------------------------------------------------------------------
 * Pairs of AIs that have found each other carry a shared attitude. It drifts toward the pair's nature
 * (their temperaments plus an old grudge), with a little random weather. Low attitude means war, high
 * means peace and then alliance. An ally of a warring empire joins the war against an enemy it does
 * not like either. */
static uint16_t hash2(uint16_t a, uint16_t b);

static int8_t grudge(uint8_t a, uint8_t b)
{
    uint8_t m = (uint8_t)((1 << a) | (1 << b));
    if (m == (uint8_t)((1 << RACE_PANTHARI) | (1 << RACE_CORVARI))) return -25;    /* cats against birds */
    if (m == (uint8_t)((1 << RACE_SSKAR) | (1 << RACE_URSARI))) return -18;
    if (m & (1 << RACE_SSKAR)) return -5;                                           /* the Sskar get along with nobody */
    if (!(m & ((1 << RACE_URSARI) | (1 << RACE_PANTHARI) | (1 << RACE_CORVARI)))) return 10;   /* Terrans and Cogwright */
    if (m & ((1 << RACE_TERRAN) | (1 << RACE_COGWRIGHT))) return 5;                 /* relaxed with everyone */
    return 0;
}

uint8_t ai_temper(uint8_t r) BANKED         /* how an AI starts out feeling about the player */
{
    int16_t t = (int16_t)ai_base[r] + grudge(r, g.player) / 2;
    return (uint8_t)(t < 5 ? 5 : (t > 95 ? 95 : t));
}

static void news(const char *what, uint8_t a, uint8_t b)
{
    if (!((g.met >> a) & 1) || !((g.met >> b) & 1) || ev_text[0]) return;
    strcpy(ev_text, what);
    strncat(ev_text, race_info[a].name, 6);
    strcat(ev_text, "-");
    strncat(ev_text, race_info[b].name, 6);
}

static void set_pair(uint8_t a, uint8_t b, uint8_t rel, uint8_t att)
{
    g.arel[a][b] = g.arel[b][a] = rel;
    g.aatt[a][b] = g.aatt[b][a] = att;
}

static uint8_t pair_contact(uint8_t a, uint8_t b)
{
    uint8_t s;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if ((g.planets[s].owner == a && seen_by(b, s)) || (g.planets[s].owner == b && seen_by(a, s))) return 1;
    }
    return 0;
}

static void war_on(uint8_t a, uint8_t b)
{
    set_pair(a, b, REL_WAR, 15);
    news("WAR: ", a, b);
}

static uint8_t wars_of(uint8_t r)
{
    uint8_t x, n = 0;
    for (x = 0; x < NUM_RACES; x++) if (x != r && systems_owned(x) && at_war(r, x)) n++;
    return n;
}

static void ai_diplo(void)
{
    uint8_t a, b, c, side, x, y, rel, at;
    int16_t t, v;
    uint16_t h;
    for (a = 0; a < NUM_RACES; a++) {
        if (is_human(a) || !systems_owned(a)) continue;
        for (b = (uint8_t)(a + 1); b < NUM_RACES; b++) {
            if (is_human(b) || !systems_owned(b)) continue;
            rel = g.arel[a][b];
            t = (int16_t)(((uint16_t)ai_base[a] + ai_base[b]) / 2) + grudge(a, b);
            if (t < 0) t = 0;
            if (rel == 0xFF) {
                if (pair_contact(a, b)) set_pair(a, b, REL_NEUTRAL, (uint8_t)t);
                continue;
            }
            v = g.aatt[a][b];
            if (rel == REL_WAR) t += 15;                     /* war weariness */
            else if (rel >= REL_PEACE) t += 8;               /* friends grow closer */
            if (v < t) v++; else if (v > t) v--;
            h = hash2((uint16_t)(g.turn ^ g.seed), (uint16_t)(a * 8 + b));
            if (h % 5 == 0) v += ((h >> 6) & 1) ? 2 : -2;
            at = (uint8_t)(v < 0 ? 0 : (v > 100 ? 100 : v));
            if (rel == REL_WAR) {
                if (at >= 30) { rel = REL_NEUTRAL; news("PEACE: ", a, b); }
            } else if (at < 20 && ((h >> 3) & 3) == 0 && !warring(a) && !warring(b)) {
                war_on(a, b);
                continue;
            } else if (rel == REL_NEUTRAL && at >= 50) rel = REL_PEACE;
            else if (rel == REL_PEACE && at >= 62) { rel = REL_ALLIED; news("ALLIES: ", a, b); }
            else if (rel == REL_PEACE && at < 40) rel = REL_NEUTRAL;
            else if (rel == REL_ALLIED && at < 50) rel = REL_PEACE;
            set_pair(a, b, rel, at);
        }
    }
    for (a = 0; a < NUM_RACES; a++) {                        /* allies are pulled into each other's wars */
        if (is_human(a) || !systems_owned(a)) continue;
        for (b = 0; b < NUM_RACES; b++) {
            if (b == a || !systems_owned(b) || !at_war(a, b)) continue;
            for (c = 0; c < NUM_RACES; c++) {
                if (c == a || c == b || is_human(c) || !systems_owned(c)) continue;
                for (side = 0; side < 2; side++) {
                    x = side ? b : a;                         /* c's friend, and the enemy of that friend */
                    y = side ? a : b;
                    if (is_human(x) || g.arel[c][x] != REL_ALLIED || at_war(c, y)) continue;
                    if (y == g.player) {
                        if (g.races[c].attitude < 45 && g.races[c].rel != REL_WAR) {
                            g.races[c].rel = REL_WAR;
                            if (g.enc_kind == ENC_NONE && ((g.met >> c) & 1)) { g.enc_race = c; g.enc_kind = ENC_WAR; }
                        } else if ((g.turn % 9) == 0) att_add(c, -3);
                    } else if (g.arel[c][y] != 0xFF && g.aatt[c][y] < 40 && wars_of(y) < 2 && (hash2((uint16_t)(g.turn ^ g.seed), (uint16_t)(c * 8 + y)) % 3) == 0) war_on(c, y);    /* nobody gets dogpiled by more than two */
                }
            }
        }
    }
}

/* AI empires that are not fighting each other swap technologies now and then. */
static void ai_trade(void)
{
    uint8_t a, b, x, y;
    for (a = 0; a < NUM_RACES; a++) {
        if (is_human(a)) continue;
        for (b = (uint8_t)(a + 1); b < NUM_RACES; b++) {
            if (is_human(b) || g.arel[a][b] == REL_WAR) continue;
            x = tech_obtainable(a, b);
            y = tech_obtainable(b, a);
            if (x != 0xFF && y != 0xFF) { tech_grant(a, x); tech_grant(b, y); }
        }
    }
}

void ai_turn(void) BANKED
{
    uint8_t r;
    alive = 0;
    for (r = 0; r < NUM_RACES; r++) if (systems_owned(r)) alive = (uint8_t)(alive | (1 << r));
    if ((g.turn % 3) == 0) ai_diplo();
    for (r = 0; r < NUM_RACES; r++) {
        if (is_human(r) || !((alive >> r) & 1)) continue;
        war_now = warring(r);
        income_now = credits_income(r);
        ai_fleets(r);
        ai_muster(r);
        ai_resupply(r);
        ai_war(r);
        ai_recall(r);
        ai_production(r);
        ai_tech(r);
        turn_tick();
    }
    if ((g.turn % 10) == 0) ai_trade();
}

/* ---- Encounters ------------------------------------------------------------------------------ */

static uint16_t hash2(uint16_t a, uint16_t b)
{
    uint16_t s = (uint16_t)(a * 7919u + b * 104729u + 0x1D2Bu);
    s = (uint16_t)(s * 25173u + 13849u);
    s = (uint16_t)(s * 25173u + 13849u);
    return (uint16_t)(s >> 4);
}

uint8_t enc_tech_idx(uint8_t race) BANKED
{
    return tech_obtainable(g.player, race);
}

uint16_t enc_demand_amount(void) BANKED
{
    uint16_t amt = (uint16_t)(25 + g.turn / 5);
    if (amt > 250) amt = 250;
    return amt;
}

static void start_enc(uint8_t r, uint8_t kind)
{
    g.enc_race = r;
    g.enc_kind = kind;
    g.races[r].enc_cd = (uint8_t)(kind == ENC_TRADE ? 10 + hash2(g.turn, (uint16_t)(r + 9)) % 12 : 24 + hash2(g.turn, (uint16_t)(r + 9)) % 20);
}

static uint8_t made_contact(uint8_t r)
{
    uint8_t s;
    for (s = 0; s < NUM_SYSTEMS; s++) {
        if (g.planets[s].owner == r && seen_by(g.player, s)) return 1;
        if (g.planets[s].owner == g.player && seen_by(r, s)) return 1;
    }
    return 0;
}

void enc_update(void) BANKED
{
    uint8_t r;
    if (g.enc_kind != ENC_NONE) return;

    for (r = 0; r < NUM_RACES; r++) {
        uint8_t a;
        if (is_human(r) || ((g.met >> r) & 1) || !systems_owned(r)) continue;
        if (!made_contact(r)) continue;
        g.met = (uint8_t)(g.met | (1 << r));
        a = g.races[r].attitude;
        if (a >= 75 && enc_tech_idx(r) != 0xFF) start_enc(r, ENC_TECH);
        else if (a < 35 && g.races[g.player].credits >= 15) start_enc(r, ENC_DEMAND);
        else start_enc(r, ENC_HELLO);
        return;
    }

    for (r = 0; r < NUM_RACES; r++) {
        RaceState *rs = &g.races[r];
        uint8_t a;
        if (is_human(r) || !((g.met >> r) & 1) || !systems_owned(r)) continue;
        if (rs->enc_cd) { rs->enc_cd--; continue; }
        if (hash2(g.turn, r) % 6 != 0) continue;
        a = rs->attitude;
        if (rs->rel == REL_WAR) {
            if (systems_owned(g.player) >= (uint8_t)(2 * systems_owned(r) + 2)) start_enc(r, ENC_SURRENDER);   /* beaten: they yield */
            else if (a >= 50) start_enc(r, ENC_PEACE);               /* ceasefire offer */
        } else if (a >= 40 && ((hash2(g.turn, (uint16_t)(r + 77)) >> 4) % 4) != 0 && trade_ai_offer(r)) {   /* usually (3 in 4) */
            start_enc(r, ENC_TRADE);                                 /* they want one of our technologies */
        } else if (a >= 80 && ((hash2(g.turn, (uint16_t)(r + 55)) >> 4) % 3) == 0 && enc_tech_idx(r) != 0xFF) {   /* free tech: rare gift */
            start_enc(r, ENC_TECH);
        } else if (a >= 55 && rs->rel < REL_PEACE) {
            start_enc(r, ENC_PEACE);
        } else if (a < 20) {
            rs->rel = REL_WAR;
            start_enc(r, ENC_WAR);
        } else if (a < 30 && g.races[g.player].credits >= 20) {
            start_enc(r, ENC_DEMAND);
        }
        if (g.enc_kind != ENC_NONE) return;
    }
}

uint8_t enc_resolve(uint8_t choice) BANKED
{
    uint8_t r = g.enc_race, out = OUT_NONE, t;
    RaceState *rs = &g.races[r];
    uint16_t amt;

    switch (g.enc_kind) {
    case ENC_HELLO:
        if (choice == 0) {
            if (rs->attitude >= 40) { rs->rel = REL_PEACE; att_add(r, 10); out = OUT_PEACE; }
            else { att_add(r, -5); out = OUT_NOPEACE; }
        } else out = OUT_BYE;
        break;
    case ENC_DEMAND:
        if (choice == 0) {
            amt = enc_demand_amount();
            if (g.races[g.player].credits < amt) return OUT_BROKE;      /* stay on this screen */
            g.races[g.player].credits = (uint16_t)(g.races[g.player].credits - amt);
            rs->credits = (uint16_t)(rs->credits + amt);
            att_add(r, 4);
            out = OUT_PAID;
        } else {
            att_add(r, -12);
            if (rs->attitude < 25) { rs->rel = REL_WAR; out = OUT_WAR; }
            else out = OUT_REFUSED;
        }
        break;
    case ENC_TECH:
        if (choice == 0) {
            t = enc_tech_idx(r);
            if (t != 0xFF) tech_grant(g.player, t);
            att_add(r, 3);
            out = OUT_TECH;
        } else { att_add(r, -2); out = OUT_DECLINED; }
        break;
    case ENC_TRADE:
        if (choice == 0) {
            tech_grant(r, g.enc_a);
            if (g.enc_b != 0xFF) tech_grant(g.player, g.enc_b);
            else {
                g.races[g.player].credits = (uint16_t)(g.races[g.player].credits + g.enc_c);
                rs->credits = (uint16_t)(rs->credits - g.enc_c);
            }
            att_add(r, 4);
            out = OUT_TRADED;
        } else { att_add(r, -1); out = OUT_DECLINED; }
        break;
    case ENC_PEACE:
        if (choice == 0) { rs->rel = REL_PEACE; att_add(r, 8); out = OUT_PEACE; }
        else { att_add(r, -3); out = OUT_DECLINED; }
        break;
    case ENC_SURRENDER:
        if (choice == 0) {                                          /* peace, and they pay for it */
            rs->rel = REL_PEACE;
            if (rs->attitude < 45) rs->attitude = 45;               /* so they do not declare war again at once */
            amt = enc_demand_amount();
            if (amt > rs->credits) amt = rs->credits;
            rs->credits = (uint16_t)(rs->credits - amt);
            g.races[g.player].credits = (uint16_t)(g.races[g.player].credits + amt);
            if (g.races[g.player].credits > 9999) g.races[g.player].credits = 9999;
            out = OUT_SURRENDER;
        } else out = OUT_DECLINED;
        break;
    case ENC_WAR:
        rs->rel = REL_WAR;
        out = OUT_WAR;
        break;
    default:
        break;
    }
    g.enc_kind = ENC_NONE;
    return out;
}

/* ---- Galactic council: the Supreme Leader vote -------------------------------------------------
 * Every living empire casts one vote. An AI votes for itself, unless it is on good terms with you
 * (peace and a high attitude) and you are at least as big as it is, or it is not aggressive and one
 * empire has grown far bigger than it, in which case it backs the strong. A leader needs every vote. */
uint8_t council_ai_vote(uint8_t r) BANKED
{
    RaceState *rs = &g.races[r];
    uint8_t mine = systems_owned(r), me = systems_owned(g.player), x, best = r, bs = 0, s, big;
    big = (uint8_t)(opt.difficulty == 0 || (opt.difficulty == 1 ? me * 3 >= mine * 2 : me >= mine));   /* the harder the game, the bigger you must be */
    if (rs->rel >= REL_PEACE && rs->attitude >= (uint8_t)(70 + 5 * opt.difficulty) && big) return g.player;
    if (rs->rel >= REL_PEACE && rs->attitude >= (uint8_t)(60 + 5 * opt.difficulty) && me >= (uint8_t)(2 * mine + 2)) return g.player;
    if (ai_base[r] >= 45) {
        for (x = 0; x < NUM_RACES; x++) {
            if (x == r || is_human(x)) continue;
            s = systems_owned(x);
            if (s >= (uint8_t)(2 * mine + 2) && s > bs) { bs = s; best = x; }
        }
    }
    return best;
}

uint8_t council_winner(uint8_t player_vote) BANKED
{
    uint8_t r, v = player_vote, w;
    for (r = 0; r < NUM_RACES; r++) {
        if (is_human(r) || !systems_owned(r)) continue;
        w = council_ai_vote(r);
        if (w != v) return 0xFF;
    }
    return v;
}
