#pragma bank 255
#include <string.h>
#include "game.h"

/* ---- Small helpers ------------------------------------------------------------ */

uint8_t fleet_total(const Fleet *f) BANKED
{
    uint8_t i;
    uint16_t n = 0;
    for (i = 0; i < NUM_SHIPS; i++) n += f->n[i];
    return (n > 255) ? 255 : (uint8_t)n;
}

uint8_t sys_dist(uint8_t a, uint8_t b) BANKED
{
    int8_t dx = (int8_t)sys_x[a] - (int8_t)sys_x[b];
    int8_t dy = (int8_t)sys_y[a] - (int8_t)sys_y[b];
    uint8_t hi, lo;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    hi = (dx > dy) ? (uint8_t)dx : (uint8_t)dy;
    lo = (dx > dy) ? (uint8_t)dy : (uint8_t)dx;
    return (uint8_t)(hi + lo / 2);
}

void explore_around(uint8_t race, uint8_t sys, uint8_t radius) BANKED
{
    uint8_t i;
    for (i = 0; i < NUM_SYSTEMS; i++) {
        if (i == sys || sys_dist(sys, i) <= radius) g.races[race].explored[i >> 3] |= (uint8_t)(1 << (i & 7));
    }
}

void att_add(uint8_t race, int8_t delta) BANKED
{
    int16_t a = (int16_t)g.races[race].attitude + delta;
    if (a < 0) a = 0;
    if (a > 100) a = 100;
    g.races[race].attitude = (uint8_t)a;
}

/* ---- Fleets ---------------------------------------------------------------------- */

/* Add one ship to the idle fleet of `owner` at `sys` (creating a fleet if needed). */
void add_ship(uint8_t owner, uint8_t sys, uint8_t type) BANKED
{
    uint8_t i, free_slot = 0xFF;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == NO_OWNER) {
            if (free_slot == 0xFF) free_slot = i;
        } else if (f->owner == owner && f->loc == sys && f->dest == NO_DEST) {
            if (f->n[type] < 99) f->n[type]++;
            return;
        }
    }
    if (free_slot != 0xFF) {
        Fleet *f = &g.fleets[free_slot];
        memset(f, 0, sizeof *f);
        f->owner = owner;
        f->loc = sys;
        f->dest = NO_DEST;
        f->n[type] = 1;
    }
}

uint8_t ships_at(uint8_t sys) BANKED
{
    uint8_t i;
    uint16_t n = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != NO_OWNER && f->dest == NO_DEST && f->loc == sys) n += fleet_total(f);
    }
    return (n > 99) ? 99 : (uint8_t)n;
}

uint8_t ships_owned(uint8_t race) BANKED
{
    uint8_t i;
    uint16_t n = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        if (g.fleets[i].owner == race) n += fleet_total(&g.fleets[i]);
    }
    return (n > 99) ? 99 : (uint8_t)n;
}

uint8_t systems_owned(uint8_t race) BANKED
{
    uint8_t i, n = 0;
    for (i = 0; i < NUM_SYSTEMS; i++) {
        if (g.planets[i].owner == race) n++;
    }
    return n;
}


/* ---- Movement, colonizing, transports ------------------------------------------------ */

uint16_t fleet_maxhp(const Fleet *f) BANKED
{
    uint8_t t;
    uint16_t hp = 0;
    for (t = 0; t < NUM_SHIPS; t++) hp = (uint16_t)(hp + f->n[t] * ship_info[t].hp);
    return hp;
}

/* A fleet that sat idle at one of its own shipyard planets since the last turn is fully repaired. */
void repair_fleets(void) BANKED
{
    uint8_t i;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == NO_OWNER || !f->wound || f->dest != NO_DEST) continue;
        if (g.planets[f->loc].owner == f->owner && mod_on(f->loc, MOD_SHIPYARD)) f->wound = 0;
    }
}

void merge_idle(uint8_t sys, uint8_t owner) BANKED
{
    uint8_t i, t, first = 0xFF;
    uint16_t s;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        Fleet *a;
        if (f->owner != owner || f->loc != sys || f->dest != NO_DEST) continue;
        if (first == 0xFF) { first = i; continue; }
        a = &g.fleets[first];
        for (t = 0; t < NUM_SHIPS; t++) {
            s = (uint16_t)(a->n[t] + f->n[t]);
            a->n[t] = (s > 99) ? 99 : (uint8_t)s;
        }
        s = (uint16_t)(a->cargo + f->cargo);
        a->cargo = (s > 250) ? 250 : (uint8_t)s;
        a->wound = (uint16_t)(a->wound + f->wound);
        f->owner = NO_OWNER;
    }
}

uint8_t fleet_eta(uint8_t fi, uint8_t dest, const uint8_t *cnt) BANKED
{
    Fleet *f = &g.fleets[fi];
    uint8_t t, spd = 255, d, e;
    if (f->owner == NO_OWNER || f->dest != NO_DEST || f->loc == dest) return 0;
    for (t = 0; t < NUM_SHIPS; t++) {
        if (!cnt[t]) continue;
        if (cnt[t] > f->n[t]) return 0;
        if (ship_speed(f->owner, t) < spd) spd = ship_speed(f->owner, t);
    }
    if (spd == 255) return 0;                         /* nothing selected */
    d = sys_dist(f->loc, dest);
    e = (uint8_t)((d + spd - 1) / spd);
    return e ? e : 1;
}

uint8_t fleet_send(uint8_t fi, uint8_t dest, const uint8_t *cnt) BANKED
{
    Fleet *f = &g.fleets[fi];
    Fleet *nf;
    uint8_t eta = fleet_eta(fi, dest, cnt);
    uint8_t t, i, all = 1, slot = 0xFF;
    uint16_t moved, tot_hp;

    if (!eta) return 0;
    for (t = 0; t < NUM_SHIPS; t++) if (cnt[t] != f->n[t]) all = 0;
    if (all) {
        f->dest = dest;
        f->eta = eta;
        return 1;
    }
    for (i = 0; i < MAX_FLEETS; i++) {
        if (g.fleets[i].owner == NO_OWNER) { slot = i; break; }
    }
    if (slot == 0xFF) return 0;
    tot_hp = fleet_maxhp(f);
    nf = &g.fleets[slot];
    memset(nf, 0, sizeof *nf);
    nf->owner = f->owner;
    nf->loc = f->loc;
    nf->dest = dest;
    nf->eta = eta;
    if (cnt[SH_TRANSPORT] && f->n[SH_TRANSPORT]) {
        moved = (uint16_t)((uint16_t)f->cargo * cnt[SH_TRANSPORT] / f->n[SH_TRANSPORT]);
        nf->cargo = (uint8_t)moved;
        f->cargo = (uint8_t)(f->cargo - moved);
    }
    for (t = 0; t < NUM_SHIPS; t++) {
        nf->n[t] = cnt[t];
        f->n[t] = (uint8_t)(f->n[t] - cnt[t]);
    }
    if (f->wound && tot_hp) {                          /* damage is shared out by hull points */
        nf->wound = (uint16_t)((uint32_t)f->wound * fleet_maxhp(nf) / tot_hp);
        f->wound = (uint16_t)(f->wound - nf->wound);
    }
    return 1;
}

uint8_t can_colonize(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    return f->owner != NO_OWNER && f->dest == NO_DEST && f->n[SH_COLONIZER] &&
           g.planets[f->loc].owner == NO_OWNER;
}

uint8_t do_colonize(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p;
    if (!can_colonize(fi)) return 0;
    p = &g.planets[f->loc];
    f->n[SH_COLONIZER]--;
    init_colony(f->loc, f->owner, 10);
    p->fact = 1;
    explore_around(f->owner, f->loc, 3);
    if (!fleet_total(f)) f->owner = NO_OWNER;
    return 1;
}

uint8_t pop_load(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p = &g.planets[f->loc];
    uint16_t room, avail, take;
    if (f->owner == NO_OWNER || f->dest != NO_DEST || p->owner != f->owner) return 0;
    room = (uint16_t)(f->n[SH_TRANSPORT] * 10);
    if (room <= f->cargo) return 0;
    room = (uint16_t)(room - f->cargo);
    avail = (p->pop > 10) ? (uint16_t)(p->pop - 10) : 0;     /* a colony keeps at least 1.0 pop */
    take = (room < avail) ? room : avail;
    if (take > 250 - f->cargo) take = (uint16_t)(250 - f->cargo);
    p->pop = (uint16_t)(p->pop - take);
    f->cargo = (uint8_t)(f->cargo + take);
    return (uint8_t)take;
}

uint8_t pop_unload(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p = &g.planets[f->loc];
    uint16_t room, put;
    if (f->owner == NO_OWNER || f->dest != NO_DEST || p->owner != f->owner || !f->cargo) return 0;
    room = (p->pop < p->max_pop) ? (uint16_t)(p->max_pop - p->pop) : 0;
    put = (f->cargo < room) ? f->cargo : room;
    p->pop = (uint16_t)(p->pop + put);
    f->cargo = (uint8_t)(f->cargo - put);
    return (uint8_t)put;
}


/* ---- Invasion --------------------------------------------------------------------------------
 * Loaded transports land on an enemy planet once its bases and defending warships are gone.
 * Troops = cargo (x1.5 for Ursari); defenders = half the planet's population (x1.5 for Ursari). */
uint8_t at_war(uint8_t a, uint8_t b) BANKED
{
    if (a == NO_OWNER || b == NO_OWNER || a == b) return 0;
    if (a == g.player) return g.races[b].rel == REL_WAR;
    if (b == g.player) return g.races[a].rel == REL_WAR;
    return g.arel[a][b] == REL_WAR;
}

uint8_t can_invade(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p;
    uint8_t i;
    if (f->owner == NO_OWNER || f->dest != NO_DEST || !f->cargo || !f->n[SH_TRANSPORT]) return 0;
    p = &g.planets[f->loc];
    if (p->owner == NO_OWNER || p->owner == f->owner || !at_war(f->owner, p->owner)) return 0;
    if (p->bases) return 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *d = &g.fleets[i];
        if (d->owner == p->owner && d->loc == f->loc && d->dest == NO_DEST &&
            (d->n[SH_FIGHTER] || d->n[SH_DESTROYER] || d->n[SH_CRUISER])) return 0;
    }
    return 1;
}

uint8_t do_invade(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p = &g.planets[f->loc];
    uint16_t troops, def;
    uint8_t old, who;
    if (!can_invade(fi)) return 0;
    old = p->owner;
    who = f->owner;
    troops = (uint16_t)f->cargo * (who == RACE_URSARI ? 15 : 10) / 10;
    def = (uint16_t)((p->pop / 2) * (old == RACE_URSARI ? 15 : 10) / 10);
    f->cargo = 0;
    f->n[SH_TRANSPORT] = 0;
    if (!fleet_total(f)) f->owner = NO_OWNER;
    {   /* both sides lose the smaller force; the war record counts whole units */
        uint16_t cas = (troops < def ? troops : def) / 10;
        if (who == g.player || old == g.player) {
            g.stats.troops_killed = (uint16_t)(g.stats.troops_killed + cas);
            g.stats.troops_lost = (uint16_t)(g.stats.troops_lost + cas);
        }
    }
    strcpy(ev_text, "");
    if (troops > def) {
        uint16_t pop = (uint16_t)(troops - def);
        uint8_t kept = (uint8_t)(p->fact / 2 + 1);
        if (pop < 10) pop = 10;
        if (pop > p->max_pop) pop = p->max_pop;
        init_colony(f->loc, who, pop);       /* modules and reserves are lost; half the factories survive */
        p->fact = kept;
        if (who == g.player) { explore_around(who, f->loc, 3); strcpy(ev_text, "CAPTURED "); g.stats.planets_taken++; }
        else if (old == g.player) { strcpy(ev_text, "LOST "); g.stats.planets_lost++; }
        if (ev_text[0]) strncat(ev_text, sys_name[f->loc], 12);
        return 2;
    }
    p->pop = (uint16_t)(p->pop > troops / 2 + 10 ? p->pop - troops / 2 : 10);
    if (who == g.player || old == g.player) strcpy(ev_text, "INVASION REPELLED");
    return 1;
}

static void ev_arrived(uint8_t sys)
{
    strcpy(ev_text, "ARRIVED AT ");
    strncat(ev_text, sys_name[sys], 12);
}

void move_fleets(void) BANKED
{
    uint8_t i;
    ev_text[0] = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == NO_OWNER || f->dest == NO_DEST) continue;
        if (f->eta > 1) { f->eta--; continue; }
        f->loc = f->dest;
        f->dest = NO_DEST;
        f->eta = 0;
        explore_around(f->owner, f->loc, (uint8_t)((f->n[SH_SCOUT] ? 4 : 2) + tfx(f->owner, FX_SCAN)));
        if (f->owner == g.player) ev_arrived(f->loc);
        merge_idle(f->loc, f->owner);
    }
}

/* ---- Combat ------------------------------------------------------------------------------
 * Each side's ships form one pool of hit points. A ship type deals ATK damage,
 * weighted by what it is shooting at: x1.5 against a type it beats, x0.5 against
 * the type that beats it. Defense bases fight like stationary guns. Attack techs
 * raise damage; armor, defense techs and planetary shields lower damage taken.
 * Three rounds per turn. */

typedef struct {
    uint8_t n[NUM_SHIPS];
    uint8_t bases;
    uint8_t ts, td;
    uint16_t wound;        /* hit points of damage already on the ships */
} Side;

static uint8_t beats(uint8_t a, uint8_t b)
{
    return (a == SH_FIGHTER && b == SH_CRUISER) || (a == SH_CRUISER && b == SH_DESTROYER) ||
           (a == SH_DESTROYER && b == SH_FIGHTER);
}

static uint16_t side_ship_max(const Side *s)
{
    uint8_t t;
    uint16_t hp = 0;
    for (t = 0; t < NUM_SHIPS; t++) hp = (uint16_t)(hp + s->n[t] * ship_info[t].hp);
    return hp;
}

static uint16_t side_max(const Side *s)           /* full health of everything on this side */
{
    return (uint16_t)(side_ship_max(s) + s->bases * BASE_HP);
}

static uint16_t side_hp(const Side *s)            /* health left */
{
    uint16_t m = side_max(s), w = s->wound;
    return (w >= m) ? 0 : (uint16_t)(m - w);
}

static uint16_t side_dmg(const Side *x, const Side *y)
{
    uint32_t dmg = 0;
    uint16_t tot = side_max(y);
    uint8_t t, u, m;
    if (!side_hp(y)) return 0;
    for (t = 0; t < 3; t++) {
        if (!x->n[t]) continue;
        for (u = 0; u < NUM_SHIPS; u++) {
            if (!y->n[u]) continue;
            m = (u < 3 && beats(t, u)) ? 3 : ((u < 3 && beats(u, t)) ? 1 : 2);
            dmg += (uint32_t)x->n[t] * ship_info[t].atk * m * (uint16_t)(y->n[u] * ship_info[u].hp);
        }
        if (y->bases) dmg += (uint32_t)x->n[t] * ship_info[t].atk * 2 * (uint16_t)(y->bases * BASE_HP);
    }
    dmg += (uint32_t)x->bases * BASE_ATK * 2 * tot;
    dmg /= (uint32_t)tot * 2;
    dmg = dmg * (100 + x->ts) / (100 + y->td);
    return (dmg > 60000) ? 60000 : (uint16_t)dmg;
}

/* Damage first wears down the side's health pool. Ships are only lost when the pool no longer
 * covers them; what is left stays wounded, so a lone ship keeps its damage from round to round. */
static void side_hit(Side *s, uint16_t dmg)
{
    uint16_t pool = side_hp(s), full = side_max(s), left, sm;
    uint8_t t;
    if (!pool) return;
    if (dmg >= pool) {
        for (t = 0; t < NUM_SHIPS; t++) s->n[t] = 0;
        s->bases = 0;
        s->wound = 0;
        return;
    }
    left = (uint16_t)(pool - dmg);
    for (t = 0; t < NUM_SHIPS; t++)
        s->n[t] = (uint8_t)(((uint32_t)s->n[t] * left + full - 1) / full);
    s->bases = (uint8_t)(((uint32_t)s->bases * left + full - 1) / full);
    full = side_max(s);
    sm = side_ship_max(s);
    s->wound = (uint16_t)(full - left);
    if (s->wound > sm) s->wound = sm;                 /* damaged bases are patched up for free */
}

static uint8_t side_ships(const Side *s)
{
    uint8_t t, n = 0;
    for (t = 0; t < NUM_SHIPS; t++) n = (uint8_t)(n + s->n[t]);
    return n;
}

static uint8_t idle_fleet(uint8_t sys, uint8_t owner)
{
    uint8_t i;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == owner && f->loc == sys && f->dest == NO_DEST) return i;
    }
    return 0xFF;
}

static void load_side(Side *s, uint8_t sys, uint8_t owner)
{
    uint8_t fi = idle_fleet(sys, owner), t;
    for (t = 0; t < NUM_SHIPS; t++) s->n[t] = (fi == 0xFF) ? 0 : g.fleets[fi].n[t];
    s->wound = (fi == 0xFF) ? 0 : g.fleets[fi].wound;
    { uint16_t sm = side_ship_max(s); if (s->wound >= sm) s->wound = sm ? (uint16_t)(sm - 1) : 0; }
    s->bases = (g.planets[sys].owner == owner) ? g.planets[sys].bases : 0;
    {
        uint16_t td = (uint16_t)(tfx(owner, FX_ARMOR) + tfx(owner, FX_DEF));
        if (g.planets[sys].owner == owner && mod_on(sys, MOD_SHIELD)) td += (owner == RACE_CORVARI ? 15 : 30);   /* poor force fields */
        if (owner == RACE_CORVARI) td += 20;                                                              /* hard to hit */
        s->ts = (uint8_t)(tfx(owner, FX_ATK) + (owner == RACE_PANTHARI ? 25 : 0));                        /* best gunners */
        s->td = (td > 250) ? 250 : (uint8_t)td;
    }
}

static void store_side(const Side *s, uint8_t sys, uint8_t owner)
{
    uint8_t fi = idle_fleet(sys, owner), t;
    if (fi != 0xFF) {
        Fleet *f = &g.fleets[fi];
        for (t = 0; t < NUM_SHIPS; t++) f->n[t] = s->n[t];
        f->wound = s->wound;
        if (f->cargo > f->n[SH_TRANSPORT] * 10) f->cargo = (uint8_t)(f->n[SH_TRANSPORT] * 10);
        if (!fleet_total(f)) f->owner = NO_OWNER;
    }
    if (g.planets[sys].owner == owner) g.planets[sys].bases = s->bases;
}

static void snap(BSnap *b, const Side *s, uint16_t full)
{
    uint8_t t;
    for (t = 0; t < NUM_SHIPS; t++) b->n[t] = s->n[t];
    b->bases = s->bases;
    b->hp = full ? (uint8_t)((uint32_t)side_hp(s) * 100 / full) : 0;
}

/* One fight at `sys` between a and b. When a is the player it is recorded for the battle scenes and the war record. */
static void fight(uint8_t sys, uint8_t a, uint8_t b)
{
    Side P, H;
    uint8_t r, p_before, h_before, human = (uint8_t)(a == g.player);
    Battle *bt;
    uint16_t pfull, hfull, dp, dh;
    merge_idle(sys, a);
    merge_idle(sys, b);
    load_side(&P, sys, a);
    load_side(&H, sys, b);
    if (!(side_ships(&P) || P.bases) || !(side_ships(&H) || H.bases) || (!side_ships(&P) && !side_ships(&H))) return;
    if (!side_dmg(&P, &H) && !side_dmg(&H, &P)) return;
    p_before = side_ships(&P);
    h_before = side_ships(&H);
    bt = (human && n_battles < MAX_BATTLES) ? &battles[n_battles] : 0;
    pfull = side_max(&P);
    hfull = side_max(&H);
    if (bt) {
        bt->sys = sys; bt->foe = b; bt->owner = g.planets[sys].owner;
        bt->pts = P.ts; bt->ptd = P.td; bt->hts = H.ts; bt->htd = H.td;
        snap(&bt->p[0], &P, pfull);
        snap(&bt->h[0], &H, hfull);
    }
    for (r = 0; r < 3; r++) {
        dp = side_dmg(&P, &H);
        dh = side_dmg(&H, &P);
        if (r == 0 && (a == RACE_PANTHARI) != (b == RACE_PANTHARI)) {      /* Panthari strike first */
            if (a == RACE_PANTHARI) { side_hit(&H, dp); dh = side_dmg(&H, &P); side_hit(&P, dh); }
            else { side_hit(&P, dh); dp = side_dmg(&P, &H); side_hit(&H, dp); }
        } else {
            side_hit(&H, dp);
            side_hit(&P, dh);
        }
        if (bt) { snap(&bt->p[r + 1], &P, pfull); snap(&bt->h[r + 1], &H, hfull); bt->rounds = (uint8_t)(r + 1); }
        if (!side_hp(&P) || !side_hp(&H)) break;
    }
    if (human) {
        g.stats.ships_killed = (uint16_t)(g.stats.ships_killed + h_before - side_ships(&H));
        g.stats.ships_lost = (uint16_t)(g.stats.ships_lost + p_before - side_ships(&P));
    }
    store_side(&P, sys, a);
    store_side(&H, sys, b);
    if (human) {
        if (!side_hp(&H) && side_hp(&P)) strcpy(ev_text, "WON AT ");
        else if (!side_ships(&P) && p_before) strcpy(ev_text, "LOST AT ");
        else strcpy(ev_text, "BATTLE AT ");
        strncat(ev_text, sys_name[sys], 9);
    }
    if (bt) {
        bt->result = (!side_hp(&H) && side_hp(&P)) ? 1 : (!side_hp(&P) && side_hp(&H)) ? 2 : 0;
        n_battles++;
    }
}

void resolve_battles(void) BANKED
{
    uint8_t sys, a, b, i, here[MAX_SYSTEMS];      /* here[]: which empires have anything in each system */
    n_battles = 0;
    memset(here, 0, sizeof here);
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != NO_OWNER && f->dest == NO_DEST) here[f->loc] |= (uint8_t)(1 << f->owner);
    }
    for (sys = 0; sys < NUM_SYSTEMS; sys++) {
        if (g.planets[sys].owner != NO_OWNER && g.planets[sys].bases) here[sys] |= (uint8_t)(1 << g.planets[sys].owner);
        if ((here[sys] & (here[sys] - 1)) == 0) continue;      /* fewer than two empires: no fight */
        for (b = 0; b < NUM_RACES; b++)
            if (b != g.player && ((here[sys] >> g.player) & 1) && ((here[sys] >> b) & 1) && at_war(g.player, b)) fight(sys, g.player, b);
        for (a = 0; a < NUM_RACES; a++) {                      /* rival against rival */
            if (a == g.player || !((here[sys] >> a) & 1)) continue;
            for (b = (uint8_t)(a + 1); b < NUM_RACES; b++)
                if (b != g.player && ((here[sys] >> b) & 1) && g.arel[a][b] == REL_WAR) fight(sys, a, b);
        }
    }
}

/* Planetary bombardment: a race with 8 Starships technologies has cruisers that pound the defence bases of an
 * enemy planet they are sitting over: each cruiser destroys one base per turn. */
uint8_t can_bombard(uint8_t race) BANKED
{
    uint16_t m = g.races[race].own[CAT_SHIPS];
    uint8_t n = 0;
    while (m) { n = (uint8_t)(n + (m & 1)); m >>= 1; }
    return (uint8_t)(n >= BOMBARD_TECHS);
}

void bombard_planets(void) BANKED
{
    uint8_t i, o, hit;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        Planet *p;
        if (f->owner == NO_OWNER || f->dest != NO_DEST || !f->n[SH_CRUISER]) continue;
        p = &g.planets[f->loc];
        o = p->owner;
        if (o == NO_OWNER || o == f->owner || !p->bases || !at_war(f->owner, o) || !can_bombard(f->owner)) continue;
        hit = f->n[SH_CRUISER];
        if (hit > p->bases) hit = p->bases;
        p->bases = (uint8_t)(p->bases - hit);
        if (f->owner == g.player || o == g.player) {
            strcpy(ev_text, "BOMBARDED ");
            strncat(ev_text, sys_name[f->loc], 12);
        }
    }
}

/* ---- Classification for the galaxy map --------------------------------------------- */

uint8_t race_class(uint8_t o) BANKED
{
    if (o == NO_OWNER) return CLS_NEUTRAL;
    if (o == g.player) return CLS_YOURS;
    if (g.races[o].rel == REL_WAR) return CLS_ENEMY;
    if (g.races[o].rel >= REL_PEACE) return CLS_FRIEND;
    return CLS_NEUTRAL;
}

/* Total trip length in turns of a travelling fleet (its eta counts down from this). */
uint8_t fleet_trip(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    uint8_t t, spd = 255, e;
    for (t = 0; t < NUM_SHIPS; t++)
        if (f->n[t] && ship_speed(f->owner, t) < spd) spd = ship_speed(f->owner, t);
    if (spd == 255 || f->dest == NO_DEST) return 1;
    e = (uint8_t)((sys_dist(f->loc, f->dest) + spd - 1) / spd);
    return e ? e : 1;
}

uint8_t sys_class(uint8_t sys) BANKED
{
    uint8_t o = g.planets[sys].owner;
    if (o == NO_OWNER) return CLS_NEUTRAL;
    if (o == g.player) return CLS_YOURS;
    if (g.races[o].rel == REL_WAR) return CLS_ENEMY;
    if (g.races[o].rel >= REL_PEACE) return CLS_FRIEND;
    return CLS_NEUTRAL;
}


