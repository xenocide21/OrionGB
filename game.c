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
            if (f->n[type] < 99) {
                uint8_t tot = fleet_total(f);
                f->ammo = (uint8_t)(((uint16_t)f->ammo * tot + 100) / (tot + 1));       /* the new ship brings full magazines */
                f->n[type]++;
            }
            return;
        }
    }
    if (free_slot == 0xFF || !fleet_slot_ok(owner)) {              /* no room: squeeze the fleets together and look again */
        fleets_compact(0xFF);
        free_slot = 0xFF;
        for (i = 0; i < MAX_FLEETS; i++) if (g.fleets[i].owner == NO_OWNER) { free_slot = i; break; }
        if (free_slot == 0xFF || !fleet_slot_ok(owner)) return;
    }
    {
        Fleet *f = &g.fleets[free_slot];
        memset(f, 0, sizeof *f);
        f->owner = owner;
        f->loc = sys;
        f->dest = NO_DEST;
        f->ammo = 100;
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
    DStat ds;
    for (t = 0; t < NUM_SHIPS; t++) {
        if (!f->n[t]) continue;
        dstat(f->owner, t, &ds);
        hp = (uint16_t)(hp + f->n[t] * ds.hp);
    }
    return hp;
}

/* A fleet that sat idle at one of its own shipyard planets since the last turn is fully repaired and restocked. */
void repair_fleets(void) BANKED
{
    uint8_t i;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == NO_OWNER || (!f->wound && f->ammo >= 100) || f->dest != NO_DEST) continue;
        if (g.planets[f->loc].owner == f->owner && mod_on(f->loc, MOD_SHIPYARD)) { f->wound = 0; f->ammo = 100; }
        else if (f->ammo < 100) {                                  /* support ships with ammo bays restock the fleet in the field */
            uint8_t t;
            uint32_t ra = 0, mx = 0;
            DStat ds;
            for (t = 0; t < NUM_SHIPS; t++) {
                if (!f->n[t]) continue;
                dstat(f->owner, t, &ds);
                if (hull_armed(ds.hull)) mx += (uint32_t)f->n[t] * ds.ammo; else ra += (uint32_t)f->n[t] * ds.aura_ammo;
            }
            if (ra && mx) { ra = ra * 100 / mx + f->ammo; f->ammo = (uint8_t)(ra > 100 ? 100 : ra); }
        }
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
        {   /* magazines mix by ship count */
            uint8_t na = fleet_total(a), nf = fleet_total(f);
            if (na + nf) a->ammo = (uint8_t)(((uint16_t)a->ammo * na + (uint16_t)f->ammo * nf) / (na + nf));
        }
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
    if (slot == 0xFF || !fleet_slot_ok(f->owner)) {                /* out of fleet slots: merge look-alike fleets and try again */
        fleets_compact(fi);
        slot = 0xFF;
        for (i = 0; i < MAX_FLEETS; i++) {
            if (g.fleets[i].owner == NO_OWNER) { slot = i; break; }
        }
        if (slot == 0xFF || !fleet_slot_ok(f->owner)) return 0;
    }
    tot_hp = fleet_maxhp(f);
    nf = &g.fleets[slot];
    memset(nf, 0, sizeof *nf);
    nf->owner = f->owner;
    nf->loc = f->loc;
    nf->dest = dest;
    nf->eta = eta;
    nf->ammo = f->ammo;
    {
        uint8_t tf = fleet_hull_n(f, HULL_TRANSPORT), tc = 0;
        for (t = 0; t < NUM_SHIPS; t++) if (cnt[t] && design_hull(f->owner, t) == HULL_TRANSPORT) tc = (uint8_t)(tc + cnt[t]);
        if (tc && tf) {
        moved = (uint16_t)((uint16_t)f->cargo * tc / tf);
        nf->cargo = (uint8_t)moved;
        f->cargo = (uint8_t)(f->cargo - moved);
        }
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
    return f->owner != NO_OWNER && f->dest == NO_DEST && fleet_hull_n(f, HULL_COLONIZER) &&
           g.planets[f->loc].owner == NO_OWNER && colony_need_tech(f->owner, g.planets[f->loc].type) == 0xFF;
}

uint8_t do_colonize(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p;
    if (!can_colonize(fi)) return 0;
    p = &g.planets[f->loc];
    {   uint8_t t;
        for (t = 0; t < NUM_SHIPS; t++) if (f->n[t] && design_hull(f->owner, t) == HULL_COLONIZER) { f->n[t]--; break; }
    }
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
    room = (uint16_t)(fleet_hull_n(f, HULL_TRANSPORT) * 10);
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
    if (mp_on && link_role == LINK_HOST) {              /* the guest's own view of the AI races */
        if (a == mp_peer) return gp.rel[b] == REL_WAR;
        if (b == mp_peer) return gp.rel[a] == REL_WAR;
    }
    return g.arel[a][b] == REL_WAR;
}

uint8_t can_invade(uint8_t fi) BANKED
{
    Fleet *f = &g.fleets[fi];
    Planet *p;
    uint8_t i;
    if (f->owner == NO_OWNER || f->dest != NO_DEST || !f->cargo || !fleet_hull_n(f, HULL_TRANSPORT)) return 0;
    p = &g.planets[f->loc];
    if (p->owner == NO_OWNER || p->owner == f->owner || !at_war(f->owner, p->owner)) return 0;
    if (p->bases) return 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *d = &g.fleets[i];
        if (d->owner == p->owner && d->loc == f->loc && d->dest == NO_DEST &&
            fleet_armed(d)) return 0;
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
    {   uint8_t t;
        for (t = 0; t < NUM_SHIPS; t++) if (design_hull(who, t) == HULL_TRANSPORT) f->n[t] = 0;
    }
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
        explore_around(f->owner, f->loc, (uint8_t)((fleet_hull_n(f, HULL_SCOUT) ? 4 : 2) + tfx(f->owner, FX_SCAN)));
        if (f->owner == g.player) ev_arrived(f->loc);
        merge_idle(f->loc, f->owner);
    }
}

/* ---- Combat ------------------------------------------------------------------------------
 * Each side is a set of groups, one per ship design, plus the planet's defense bases. A group has a pool
 * of hit points (ships die as the pool drops below what they need), an ammunition pool for its ballistic
 * weapons and a charge pool for its energy weapons. Six rounds a turn:
 *   - ballistic weapons fire one shot each per round while ammunition lasts (it is not refilled until a
 *     friendly shipyard); energy weapons fire while the capacitors hold charge, then recharge at the
 *     rate the reactors give;
 *   - everything a side fires is spread over the enemy groups by their share of the enemy's hit points,
 *     and each group takes it through its own armor/shield/evasion (armor stops ballistic shots best,
 *     shields stop energy best);
 *   - repair bots mend a part of the damage every round.
 * Wounds, ammunition and surviving ships are written back to the fleet afterwards. */

#define ROUNDS 6

typedef struct {
    uint8_t  n, d;
    DStat    s;
    uint16_t pool, ammo, chg;
} Grp;

typedef struct {
    Grp     g[NUM_SHIPS + 1];      /* the last group is the defense bases */
    uint8_t owner;
    uint8_t ammo_pct;              /* the fleet's magazines at the start (kept when nothing here uses ammo) */
    uint8_t a_dmg, a_ev;           /* support ships: fleet-wide damage bonus and evasion, percent */
    uint16_t a_chg, a_rech, ne_tot;   /* support ships: extra capacitor charge and recharge, energy weapons in the fleet */
} Side;

static Side SP, SH;
#define BASEG NUM_SHIPS

/* the share of a support pool that falls to group x (by its energy weapons) */
static uint16_t ash(const Side *s, const Grp *x, uint16_t tot)
{
    return s->ne_tot ? (uint16_t)((uint32_t)tot * x->n * x->s.ne / s->ne_tot) : 0;
}

static uint16_t grp_full(const Grp *x) { return (uint16_t)(x->n * x->s.hp); }

static uint16_t side_pool(const Side *s)
{
    uint8_t i;
    uint16_t p = 0;
    for (i = 0; i <= NUM_SHIPS; i++) p = (uint16_t)(p + s->g[i].pool);
    return p;
}

static uint16_t side_full(const Side *s)
{
    uint8_t i;
    uint16_t p = 0;
    for (i = 0; i <= NUM_SHIPS; i++) p = (uint16_t)(p + grp_full(&s->g[i]));
    return p;
}

static uint8_t side_ships(const Side *s)
{
    uint8_t i, n = 0;
    for (i = 0; i < NUM_SHIPS; i++) n = (uint8_t)(n + s->g[i].n);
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
    uint8_t fi = idle_fleet(sys, owner), t, tier = g.races[owner].tier[CAT_SHIPS];
    uint16_t full = 0, wound = 0;
    Grp *x;
    memset(s, 0, sizeof *s);
    s->owner = owner;
    s->ammo_pct = 100;
    if (fi != 0xFF) {
        Fleet *f = &g.fleets[fi];
        s->ammo_pct = f->ammo;
        for (t = 0; t < NUM_SHIPS; t++) {
            if (!f->n[t]) continue;
            x = &s->g[t];
            x->n = f->n[t];
            x->d = t;
            dstat(owner, t, &x->s);
            full = (uint16_t)(full + grp_full(x));
            x->ammo = (uint16_t)((uint32_t)x->n * x->s.ammo * f->ammo / 100);
            x->chg = (uint16_t)(x->n * x->s.cap);
        }
        {   /* support ships lend their ammo bays, capacitors, reactors and controls to the fleet */
            uint16_t ra = 0, nsup = 0, narm = 0;
            for (t = 0; t < NUM_SHIPS; t++) {
                x = &s->g[t];
                if (!x->n) continue;
                if (hull_armed(x->s.hull)) { narm = (uint16_t)(narm + x->n); continue; }
                if (x->s.aura_dmg || x->s.aura_ev) nsup = (uint16_t)(nsup + x->n);
                ra = (uint16_t)(ra + x->n * x->s.aura_ammo);
                s->a_chg = (uint16_t)(s->a_chg + x->n * x->s.aura_chg);
                s->a_rech = (uint16_t)(s->a_rech + x->n * x->s.aura_rech);
                if (x->s.aura_dmg > s->a_dmg) s->a_dmg = x->s.aura_dmg;
                if (x->s.aura_ev > s->a_ev) s->a_ev = x->s.aura_ev;
            }
            if (narm && nsup * 5 < narm) {                   /* a support ship covers about five warships */
                s->a_dmg = (uint8_t)(s->a_dmg * nsup * 5 / narm);
                s->a_ev = (uint8_t)(s->a_ev * nsup * 5 / narm);
            }
            for (t = 0; t < NUM_SHIPS; t++) {
                x = &s->g[t];
                if (x->n && hull_armed(x->s.hull)) s->ne_tot = (uint16_t)(s->ne_tot + x->n * x->s.ne);
            }
            for (t = 0; t < NUM_SHIPS; t++) {
                x = &s->g[t];
                if (!x->n || !hull_armed(x->s.hull)) continue;
                x->chg = (uint16_t)(x->chg + ash(s, x, s->a_chg));
                if (x->s.nb && ra) {                         /* ammo from the support ships tops the magazines up */
                    uint16_t mx = (uint16_t)(x->n * x->s.ammo), need = (uint16_t)(mx - x->ammo);
                    if (need > ra) need = ra;
                    x->ammo = (uint16_t)(x->ammo + need);
                    ra = (uint16_t)(ra - need);
                }
            }
            for (t = 0; t < NUM_SHIPS; t++) {                /* repair bots on a support ship mend the whole fleet */
                uint8_t k;
                x = &s->g[t];
                if (!x->n || hull_armed(x->s.hull) || !x->s.aura_regen) continue;
                for (k = 0; k < NUM_SHIPS; k++) if (s->g[k].n && s->g[k].s.regen < x->s.aura_regen) s->g[k].s.regen = x->s.aura_regen;
            }
        }
        wound = f->wound;
        if (wound >= full) wound = full ? (uint16_t)(full - 1) : 0;
        for (t = 0; t < NUM_SHIPS; t++) {
            x = &s->g[t];
            if (!x->n) continue;
            x->pool = (uint16_t)(grp_full(x) - (uint16_t)((uint32_t)wound * grp_full(x) / full));
            if (!x->pool) x->pool = 1;
        }
    }
    if (g.planets[sys].owner == owner && g.planets[sys].bases) {
        uint8_t rb, re, ev = (uint8_t)(owner == RACE_CORVARI ? 20 : 0), sh = 0;
        x = &s->g[BASEG];
        x->n = g.planets[sys].bases;
        x->d = BASEG;
        x->s.hull = HULL_NONE;
        x->s.hp = (uint16_t)(BASE_HP + tier);
        x->s.edmg = (uint16_t)(BASE_ATK + tier);
        x->s.ne = 1;                                      /* ecost 0: bases never run dry */
        if (mod_on(sys, MOD_SHIELD)) sh = (uint8_t)(owner == RACE_CORVARI ? 15 : 30);   /* poor force fields */
        rb = (uint8_t)((100 - (10 + 3 * tier)) * (100 - ev) / 100 * (100 - sh) / 100);
        re = rb;
        x->s.resB = (uint8_t)(100 - rb);
        x->s.resE = (uint8_t)(100 - re);
        x->pool = grp_full(x);
    }
}

static void store_side(const Side *s, uint8_t sys, uint8_t owner)
{
    uint8_t fi = idle_fleet(sys, owner), t;
    if (fi != 0xFF) {
        Fleet *f = &g.fleets[fi];
        uint16_t w = 0, am = 0, amax = 0;
        for (t = 0; t < NUM_SHIPS; t++) {
            const Grp *x = &s->g[t];
            f->n[t] = x->n;
            if (x->n) w = (uint16_t)(w + (grp_full(x) - x->pool));
            am = (uint16_t)(am + x->ammo);
            amax = (uint16_t)(amax + x->n * x->s.ammo);
        }
        f->wound = w;
        if (amax) f->ammo = (uint8_t)((uint32_t)am * 100 / amax);
        {
            uint8_t tc = fleet_hull_n(f, HULL_TRANSPORT);
            if (f->cargo > tc * 10) f->cargo = (uint8_t)(tc * 10);
        }
        if (!fleet_total(f)) f->owner = NO_OWNER;
    }
    if (g.planets[sys].owner == owner) g.planets[sys].bases = s->g[BASEG].n;
}

/* what the side fires this round; uses up ammunition and charge */
static void side_fire(Side *s, uint16_t *outB, uint16_t *outE)
{
    uint8_t i;
    uint32_t b = 0, e = 0;
    for (i = 0; i <= NUM_SHIPS; i++) {
        Grp *x = &s->g[i];
        if (!x->n || !x->pool) continue;
        if (x->s.nb) {
            uint16_t shots = (uint16_t)(x->n * x->s.nb);
            if (shots > x->ammo) shots = x->ammo;
            x->ammo = (uint16_t)(x->ammo - shots);
            b += (uint32_t)x->s.bdmg * shots / x->s.nb;
        }
        if (x->s.ne) {
            if (!x->s.ecost) e += (uint32_t)x->n * x->s.edmg;                            /* bases */
            else {
                uint16_t need = (uint16_t)(x->n * x->s.ecost);
                if (x->chg >= need) { e += (uint32_t)x->n * x->s.edmg; x->chg = (uint16_t)(x->chg - need); }
                else { e += (uint32_t)x->s.edmg * x->chg / x->s.ecost; x->chg = 0; }
            }
        }
    }
    b = b * (100 + s->a_dmg) / 100;
    e = e * (100 + s->a_dmg) / 100;
    *outB = (b > 60000) ? 60000 : (uint16_t)b;
    *outE = (e > 60000) ? 60000 : (uint16_t)e;
}

static void side_hit(Side *s, uint16_t b, uint16_t e)
{
    uint8_t i;
    uint16_t tot = side_pool(s);
    if (!tot || (!b && !e)) return;
    for (i = 0; i <= NUM_SHIPS; i++) {
        Grp *x = &s->g[i];
        uint32_t raw, d;
        uint8_t n0;
        if (!x->n || !x->pool) continue;
        raw = ((uint32_t)b * (100 - x->s.resB) + (uint32_t)e * (100 - x->s.resE)) / 100;
        raw = raw * (100 - s->a_ev) / 100;                       /* support ships' ECM */
        d = raw * (uint16_t)((uint32_t)x->pool * 256 / tot) / 256;
        n0 = x->n;
        if (d >= x->pool) x->pool = 0; else x->pool = (uint16_t)(x->pool - d);
        x->n = (uint8_t)((x->pool + x->s.hp - 1) / x->s.hp);
        if (x->n != n0) {                                       /* the dead take their ammunition and charge with them */
            x->ammo = (uint16_t)((uint32_t)x->ammo * x->n / n0);
            x->chg = (uint16_t)((uint32_t)x->chg * x->n / n0);
        }
    }
}

/* end of round: capacitors recharge, repair bots mend */
static void side_tick(Side *s)
{
    uint8_t i;
    for (i = 0; i < NUM_SHIPS; i++) {
        Grp *x = &s->g[i];
        uint16_t cap, full;
        if (!x->n) continue;
        cap = (uint16_t)(x->n * x->s.cap + ash(s, x, s->a_chg));
        x->chg = (uint16_t)(x->chg + x->n * x->s.rech + ash(s, x, s->a_rech));
        if (x->chg > cap) x->chg = cap;
        if (x->s.regen) {
            full = grp_full(x);
            x->pool = (uint16_t)(x->pool + (uint32_t)full * x->s.regen / 100);
            if (x->pool > full) x->pool = full;
        }
    }
    s->g[BASEG].pool = grp_full(&s->g[BASEG]);                  /* damaged bases are patched up for free */
}

static uint8_t side_can_hurt(const Side *s)
{
    uint8_t i;
    for (i = 0; i <= NUM_SHIPS; i++) {
        const Grp *x = &s->g[i];
        if (x->n && ((x->s.nb && x->ammo) || x->s.ne)) return 1;
    }
    return 0;
}

static void snap(BSnap *b, const Side *s, uint16_t full)
{
    uint8_t t, c;
    for (c = 0; c < 4; c++) b->n[c] = 0;
    for (t = 0; t < NUM_SHIPS; t++) {
        if (!s->g[t].n) continue;
        c = s->g[t].s.hull;
        if (c > 3) c = 3;
        b->n[c] = (uint8_t)(b->n[c] + s->g[t].n);
    }
    b->bases = s->g[BASEG].n;
    b->hp = full ? (uint8_t)((uint32_t)side_pool(s) * 100 / full) : 0;
}

/* One fight at `sys` between a and b. When a is the player it is recorded for the battle scenes and the war record. */
static void fight(uint8_t sys, uint8_t a, uint8_t b)
{
    uint8_t r, p_before, h_before, human, hum2, first, pb, hb;
    Battle *bt;
    uint16_t pfull, hfull, bp, ep, bh, eh;
    if (mp_on && b == mp_peer && a != g.player) { r = a; a = b; b = r; }      /* the second human is always "you" in his own record */
    human = (uint8_t)(a == g.player);
    hum2 = (uint8_t)(mp_on && a == mp_peer && a != g.player);
    merge_idle(sys, a);
    merge_idle(sys, b);
    load_side(&SP, sys, a);
    load_side(&SH, sys, b);
    if (!(side_ships(&SP) || SP.g[BASEG].n) || !(side_ships(&SH) || SH.g[BASEG].n) || (!side_ships(&SP) && !side_ships(&SH))) return;
    if (!side_can_hurt(&SP) && !side_can_hurt(&SH)) return;
    p_before = side_ships(&SP);
    h_before = side_ships(&SH);
    bt = 0;
    if (human && n_battles < MAX_BATTLES) bt = &battles[n_battles];
    else if (hum2 && mp_buf[0] < MP_NBAT) bt = &((Battle *)(mp_buf + 1))[mp_buf[0]];      /* kept for the other player's replay */
    pfull = side_full(&SP);
    hfull = side_full(&SH);
    if (bt) {
        bt->sys = sys; bt->foe = b; bt->owner = g.planets[sys].owner;
        bt->pts = bt->ptd = bt->hts = bt->htd = 0;
        bt->rounds = 0;
        snap(&bt->p[0], &SP, pfull);
        snap(&bt->h[0], &SH, hfull);
    }
    first = (uint8_t)((a == RACE_PANTHARI) != (b == RACE_PANTHARI));            /* Panthari strike first */
    for (r = 0; r < ROUNDS; r++) {
        if (r == 0 && first) {
            if (a == RACE_PANTHARI) { side_fire(&SP, &bp, &ep); side_hit(&SH, bp, ep); side_fire(&SH, &bh, &eh); side_hit(&SP, bh, eh); }
            else { side_fire(&SH, &bh, &eh); side_hit(&SP, bh, eh); side_fire(&SP, &bp, &ep); side_hit(&SH, bp, ep); }
        } else {
            side_fire(&SP, &bp, &ep);
            side_fire(&SH, &bh, &eh);
            side_hit(&SH, bp, ep);
            side_hit(&SP, bh, eh);
        }
        side_tick(&SP);
        side_tick(&SH);
        pb = (uint8_t)!side_pool(&SP);
        hb = (uint8_t)!side_pool(&SH);
        if (bt && (((r & 1) && r < ROUNDS) || pb || hb || r == ROUNDS - 1) && bt->rounds < 3) {
            snap(&bt->p[bt->rounds + 1], &SP, pfull);
            snap(&bt->h[bt->rounds + 1], &SH, hfull);
            bt->rounds++;
        }
        if (pb || hb) break;
        if (!side_can_hurt(&SP) && !side_can_hurt(&SH)) break;                  /* both sides spent */
    }
    if (human) {
        g.stats.ships_killed = (uint16_t)(g.stats.ships_killed + h_before - side_ships(&SH));
        g.stats.ships_lost = (uint16_t)(g.stats.ships_lost + p_before - side_ships(&SP));
    }
    if (hum2) {
        gp.stats.ships_killed = (uint16_t)(gp.stats.ships_killed + h_before - side_ships(&SH));
        gp.stats.ships_lost = (uint16_t)(gp.stats.ships_lost + p_before - side_ships(&SP));
    }
    store_side(&SP, sys, a);
    store_side(&SH, sys, b);
    if (human) {
        if (!side_pool(&SH) && side_pool(&SP)) strcpy(ev_text, "WON AT ");
        else if (!side_ships(&SP) && p_before) strcpy(ev_text, "LOST AT ");
        else strcpy(ev_text, "BATTLE AT ");
        strncat(ev_text, sys_name[sys], 9);
    }
    if (bt) {
        bt->result = (!side_pool(&SH) && side_pool(&SP)) ? 1 : (!side_pool(&SP) && side_pool(&SH)) ? 2 : 0;
        if (hum2) mp_buf[0]++; else n_battles++;
    }
}

void resolve_battles(void) BANKED
{
    uint8_t sys, a, b, i, here[MAX_SYSTEMS];      /* here[]: which empires have anything in each system */
    n_battles = 0;
    if (mp_on) mp_buf[0] = 0;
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
        if (f->owner == NO_OWNER || f->dest != NO_DEST || !fleet_hull_n(f, HULL_CRUISER)) continue;
        p = &g.planets[f->loc];
        o = p->owner;
        if (o == NO_OWNER || o == f->owner || !p->bases || !at_war(f->owner, o) || !can_bombard(f->owner)) continue;
        hit = fleet_hull_n(f, HULL_CRUISER);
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


