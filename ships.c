#pragma bank 255
#include <string.h>
#include "game.h"

/*
 * Ship hulls, modules and designs (v1.2).
 *
 * A DESIGN is a hull plus up to 8 modules in its slots. Fleets count ships per design slot
 * (Fleet.n[d]); the player edits his ten slots on the Design screen, the AI's six slots are rebuilt by
 * ai_design_make() whenever its technology changes (its ships upgrade for free, as the old global
 * attack/armor techs did).
 *
 * Modules come in the size of the hull they sit in (Z = 1, 2, 3 for small, medium, large hulls): damage,
 * armor points, storage and power scale with Z, and so does their price. Resistances do not.
 *
 *   ballistic weapons  fire a shot a round and use one ammo each; ammo runs out, only a friendly
 *                      shipyard refills it
 *   energy weapons     draw charge from the ship's capacitors, which refill every round at the rate
 *                      the reactors provide
 *   armor              adds hit points and resists ballistic shots fully, energy shots by half
 *   shields            resist energy shots fully, ballistic shots by half
 *   engines            raise speed;  controls: targeting (+damage), ECM (harder to hit), repair bots
 *
 * Everything here is banked; other banks use the accessor functions.
 */

/* Slot layout, one letter per slot: W weapon, E engine, P power source, D defense (armor or shield),
 * A accessory (ammo bay, capacitor or a control module). Bigger hulls have more slots of the busier kinds. */
typedef struct { const char *name; const char *lay; uint8_t slots, hp, speed, req, z; uint16_t cost; } Hull;
static const Hull hulls[NUM_HULLS] = {
    { "FIGHTER",   "WEPDA",    5,  4, 5, 0, 1,  60 },
    { "DESTROYER", "WWEPDA",   6, 10, 4, 1, 2, 150 },
    { "CRUISER",   "WWWEPDDA", 8, 24, 3, 3, 3, 320 },
    { "SCOUT",     "EPDA",     4,  2, 7, 0, 1,  50 },
    { "COLONIZER", "EPDA",     4,  6, 3, 0, 1, 400 },
    { "TRANSPORT", "EPDA",     4,  6, 3, 0, 1, 150 }
};

typedef struct { const char *name; uint8_t kind, a, b; uint16_t cost; } SMod;
static const SMod smods[NUM_SMODS] = {
    { "EMPTY",       K_NONE, 0,  0,   0 },
    { "MASS DRIVER", K_BAL,  3,  0,  40 },
    { "MISSILE BAY", K_BAL,  5,  0,  58 },
    { "ANTIMAT MSL", K_BAL,  9,  0, 130 },
    { "PULSE LASER", K_EN,   4,  2,  42 },
    { "PHASOR",      K_EN,   7,  3,  70 },
    { "PLASMA GUN",  K_EN,  13,  5, 100 },
    { "STEEL PLATE", K_ARM,  2,  7,  10 },
    { "COMPOSITE",   K_ARM,  4, 12,  25 },
    { "TITANIUM",    K_ARM,  6, 17,  38 },
    { "REACTIVE",    K_ARM,  8, 22,  58 },
    { "ADAMANTIUM",  K_ARM, 11, 27,  85 },
    { "NEUTRONIUM",  K_ARM, 15, 32, 110 },
    { "DEFLECTOR",   K_SHD, 22,  0,  48 },
    { "ADV SHIELD",  K_SHD, 34,  0,  75 },
    { "INERTIAL",    K_SHD, 45,  0, 115 },
    { "ION THRUST",  K_ENG,  1,  0,  20 },
    { "FUSION DRV",  K_ENG,  2,  0,  60 },
    { "WARP DRIVE",  K_ENG,  3,  0, 100 },
    { "HYPERDRIVE",  K_ENG,  4,  0, 110 },
    { "BASIC RCTR",  K_PWR,  2,  0,  30 },
    { "FUSION RCTR", K_PWR,  4,  0,  70 },
    { "ZERO POINT",  K_PWR,  7,  0,  95 },
    { "AMMO BAY",    K_AMMO, 4,  0,  25 },
    { "CAPACITOR",   K_CAP,  6,  0,  30 },
    { "TARGETING",   K_CTL, 15,  0,  60 },
    { "ECM JAMMER",  K_CTL,  0, 15,  60 },
    { "NEURAL LINK", K_CTL, 25,  0, 110 },
    { "REPAIR BOTS", K_CTL,  0,  0, 100 }
};

/* what each race is good at, percent: ballistic damage, energy damage, armor points, shield strength */
typedef struct { uint8_t bal, en, arm, shd, evade; } Prof;
static const Prof prof[NUM_RACES] = {
    {  5,  5,  5,  5,  0 },     /* Terrans: all-rounders */
    {  0, 20,  0, 15,  0 },     /* Cogwright: energy and shields */
    { 20,  0,  0,  0,  0 },     /* Sskar: ballistic */
    {  0,  0, 25,  0,  0 },     /* Ursari: armor */
    { 25, 25,  0,  0,  0 },     /* Panthari: best gunners */
    {  0,  0,  0,  0, 20 }      /* Corvari: hard to hit */
};

uint8_t hull_slots(uint8_t h) BANKED { return hulls[h].slots; }
uint8_t hull_z(uint8_t h) BANKED { return hulls[h].z; }
uint8_t hull_req(uint8_t h) BANKED { return hulls[h].req; }
void hull_name(uint8_t h, char *out) BANKED { strcpy(out, hulls[h].name); }
uint8_t hull_armed(uint8_t h) BANKED { return (uint8_t)(h <= HULL_CRUISER); }
uint8_t smod_kind(uint8_t m) BANKED { return smods[m].kind; }
void smod_name(uint8_t m, char *out) BANKED { strcpy(out, smods[m].name); }
uint16_t smod_cost(uint8_t m, uint8_t z) BANKED { return (uint16_t)(smods[m].cost * z); }
uint8_t smod_a(uint8_t m) BANKED { return smods[m].a; }
uint8_t smod_b(uint8_t m) BANKED { return smods[m].b; }

/* Does this module fit slot i of this hull? The slot letter must match the module's kind. */
uint8_t smod_fits(uint8_t hull, uint8_t i, uint8_t m) BANKED
{
    uint8_t k = smods[m].kind;
    char c = hulls[hull].lay[i];
    switch (c) {
    case 'W': return (uint8_t)(k == K_BAL || k == K_EN);
    case 'E': return (uint8_t)(k == K_ENG);
    case 'P': return (uint8_t)(k == K_PWR);
    case 'D': return (uint8_t)(k == K_ARM || k == K_SHD);
    default:  return (uint8_t)(k == K_AMMO || k == K_CAP || k == K_CTL);
    }
}

char hull_slot_type(uint8_t h, uint8_t i) BANKED { return hulls[h].lay[i]; }

/* ---- Designs --------------------------------------------------------------------- */

static Design ai_des[NUM_RACES][AI_DES];

static const Design *dptr(uint8_t race, uint8_t d)
{
    if (race == g.player) return &g.pdes[d];
    if (mp_on && race == mp_peer) return (d < NUM_SHIPS) ? &mp_des[d] : 0;
    return (d < AI_DES) ? &ai_des[race][d] : 0;
}

uint8_t design_hull(uint8_t race, uint8_t d) BANKED
{
    const Design *p = dptr(race, d);
    return p ? p->hull : HULL_NONE;
}

void design_get(uint8_t race, uint8_t d, Design *o) BANKED
{
    const Design *p = dptr(race, d);
    if (p) *o = *p; else memset(o, 0, sizeof *o), o->hull = HULL_NONE;
}

void design_name(uint8_t race, uint8_t d, char *out) BANKED
{
    const Design *p = dptr(race, d);
    if (!p || p->hull == HULL_NONE) { strcpy(out, "-"); return; }
    if (race == g.player && p->name[0]) strcpy(out, p->name);
    else strcpy(out, hulls[p->hull].name);
}

/* ---- Statistics ------------------------------------------------------------------ */

void dstat_of(uint8_t race, const Design *d, DStat *o) BANKED
{
    uint8_t i, z, nm, k, bestE = 0, nE = 0, remB = 100, remE = 100, ctl = 0, evade = 0, aev, bays = 0, caps = 0, rct = 0;
    const Hull *h;
    uint16_t hp, cost, bd = 0, ed = 0, ec = 0;
    const Prof *pr = &prof[race];

    memset(o, 0, sizeof *o);
    if (d->hull == HULL_NONE) return;
    h = &hulls[d->hull];
    z = h->z;
    hp = h->hp;
    cost = h->cost;
    for (i = 0; i < h->slots; i++) {
        nm = d->mod[i];
        if (!nm || nm >= NUM_SMODS || !smod_fits(d->hull, i, nm)) continue;
        k = smods[nm].kind;
        cost = (uint16_t)(cost + smods[nm].cost * z);
        switch (k) {
        case K_BAL: bd = (uint16_t)(bd + smods[nm].a * z); o->nb++; break;
        case K_EN:  ed = (uint16_t)(ed + smods[nm].a * z); ec = (uint16_t)(ec + (smods[nm].b * z + 1) / 2); o->ne++; break;
        case K_ARM: {
            uint16_t ah = (uint16_t)(smods[nm].a * z * (100 + pr->arm) / 100);
            uint8_t r = smods[nm].b;
            hp = (uint16_t)(hp + ah);
            remB = (uint8_t)(remB * (100 - r) / 100);
            remE = (uint8_t)(remE * (100 - r / 2) / 100);
            break;
        }
        case K_SHD: {
            uint8_t r = (uint8_t)(smods[nm].a * (100 + pr->shd) / 100);
            if (r > 70) r = 70;
            remE = (uint8_t)(remE * (100 - r) / 100);
            remB = (uint8_t)(remB * (100 - r / 2) / 100);
            hp = (uint16_t)(hp + smods[nm].a * z / 5);                /* a shield also soaks some damage */
            break;
        }
        case K_ENG: if (smods[nm].a > bestE) bestE = smods[nm].a; nE++; break;
        case K_PWR: rct = (uint8_t)(rct + smods[nm].a); break;
        case K_AMMO: bays++; break;
        case K_CAP: caps++; break;
        case K_CTL:
            if (nm == SM_ECM) evade = (uint8_t)(evade + smods[nm].b);
            else if (nm == SM_REPAIR) o->regen = 12;
            else ctl = (uint8_t)(ctl + smods[nm].a);
            break;
        }
    }
    aev = evade;
    if (pr->evade) evade = (uint8_t)(evade + pr->evade);
    if (evade) {
        remB = (uint8_t)(remB * (100 - evade) / 100);
        remE = (uint8_t)(remE * (100 - evade) / 100);
    }
    if (remB < 15) remB = 15;
    if (remE < 15) remE = 15;
    o->hull = d->hull;
    o->hp = hp;
    o->cost = cost;
    o->resB = (uint8_t)(100 - remB);
    o->resE = (uint8_t)(100 - remE);
    o->bdmg = (uint16_t)((uint32_t)bd * (100 + ctl + pr->bal) / 100);
    o->edmg = (uint16_t)((uint32_t)ed * (100 + ctl + pr->en) / 100);
    o->ecost = ec;
    o->ammo = o->nb ? (uint16_t)((4 + 4 * bays) * z) : 0;
    o->cap = o->ne ? (uint16_t)((4 + 6 * caps) * z) : 0;
    o->rech = (uint8_t)((1 + rct) * z);
    o->speed = (uint8_t)(h->speed + bestE + (nE > 1 ? 1 : 0) + (race == RACE_CORVARI));
    o->z = z;
    (void)nE;
    o->power = (uint16_t)((uint32_t)(o->bdmg + o->edmg) * hp / 3);
    if (!hull_armed(d->hull)) {                              /* a support ship: its accessories serve the whole fleet */
        o->aura_ammo = (uint16_t)(bays * 4 * z);
        o->aura_chg = (uint16_t)(caps * 6 * z);
        o->aura_rech = (uint8_t)(rct * z);
        o->aura_dmg = ctl;
        o->aura_ev = (uint8_t)(aev > 60 ? 60 : aev);
        o->aura_regen = o->regen;
    }
}

void dstat(uint8_t race, uint8_t d, DStat *o) BANKED
{
    const Design *p = dptr(race, d);
    if (!p) { memset(o, 0, sizeof *o); return; }
    dstat_of(race, p, o);
}

static uint16_t pct_off(uint16_t v, uint8_t off)
{
    if (off > 60) off = 60;
    return (uint16_t)((uint32_t)v * (100 - off) / 100);
}

uint16_t ship_cost(uint8_t race, uint8_t d) BANKED
{
    DStat s;
    dstat(race, d, &s);
    return (uint16_t)((uint32_t)pct_off(s.cost, tfx(race, FX_SHIP_COST)) * 3 / 5);   /* build price; upkeep and power use the full figure */
}

uint16_t ship_cost_of(uint8_t race, const Design *d) BANKED
{
    DStat s;
    dstat_of(race, d, &s);
    return (uint16_t)((uint32_t)pct_off(s.cost, tfx(race, FX_SHIP_COST)) * 3 / 5);
}

uint8_t ship_unlocked(uint8_t race, uint8_t d) BANKED
{
    uint8_t h = design_hull(race, d);
    return (uint8_t)(h != HULL_NONE && g.races[race].tier[CAT_SHIPS] >= hulls[h].req);
}

uint8_t hull_unlocked(uint8_t race, uint8_t h) BANKED
{
    return (uint8_t)(g.races[race].tier[CAT_SHIPS] >= hulls[h].req);
}

uint8_t ship_speed(uint8_t race, uint8_t d) BANKED
{
    DStat s;
    dstat(race, d, &s);
    return s.speed ? s.speed : 1;
}

/* ---- Default designs and the AI's designer ------------------------------------------ */

static void put(Design *d, uint8_t hull, uint8_t a, uint8_t b, uint8_t c, uint8_t e, uint8_t f, uint8_t g_, uint8_t h_, uint8_t i_)
{
    memset(d, 0, sizeof *d);
    d->hull = hull;
    d->mod[0] = a; d->mod[1] = b; d->mod[2] = c; d->mod[3] = e; d->mod[4] = f; d->mod[5] = g_; d->mod[6] = h_; d->mod[7] = i_;
}

/* The six standard designs every empire starts with. */
void design_default(uint8_t d, Design *o) BANKED
{
    switch (d) {
    case 0: put(o, HULL_FIGHTER,   SM_MASS, 0, 0, SM_STEEL, SM_AMMO, 0, 0, 0); break;
    case 1: put(o, HULL_DESTROYER, SM_MASS, SM_MASS, 0, 0, SM_STEEL, SM_AMMO, 0, 0); break;
    case 2: put(o, HULL_CRUISER,   SM_MASS, SM_MASS, SM_MASS, 0, 0, SM_STEEL, SM_STEEL, SM_AMMO); break;
    case 3: put(o, HULL_SCOUT, 0, 0, 0, 0, 0, 0, 0, 0); break;
    case 4: put(o, HULL_COLONIZER, 0, 0, 0, 0, 0, 0, 0, 0); break;
    case 5: put(o, HULL_TRANSPORT, 0, 0, 0, 0, 0, 0, 0, 0); break;
    default: put(o, HULL_NONE, 0, 0, 0, 0, 0, 0, 0, 0); break;
    }
    if (o->hull != HULL_NONE) strcpy(o->name, hulls[o->hull].name);
}

/* modules the race may fit (bit per module id), from tech.c */
static uint8_t have(uint32_t u, uint8_t m) { return (uint8_t)((u >> m) & 1); }

/* Best module of a kind: highest effect value among those unlocked. */
static uint8_t best(uint32_t u, uint8_t kind)
{
    uint8_t m, b = 0;
    for (m = 1; m < NUM_SMODS; m++) {
        if (smods[m].kind != kind || !have(u, m)) continue;
        if (!b || smods[m].a >= smods[b].a) b = m;
    }
    return b;
}

/* Fill a design for `race` from its unlocked modules, slot by slot: the best weapon the race favours, an engine and
 * power source where they pay (a reactor for energy weapons), armor with a shield in the last defense slot, and an
 * accessory (ammo bay, or capacitor, or a control module on cruisers). */
static void ai_design_make(uint8_t race, uint8_t slot, Design *o)
{
    uint32_t u = smods_unlocked(race);
    uint8_t hull, s, i, energy, nd = 0, ndef = 0;
    uint8_t bal = best(u, K_BAL), en = best(u, K_EN), arm = best(u, K_ARM), shd = best(u, K_SHD);
    uint8_t rct = best(u, K_PWR), eng = best(u, K_ENG), wm;

    design_default(slot, o);
    if (slot >= 3) return;                                  /* scout, colonizer, transport: bare hulls */
    hull = o->hull;
    s = hulls[hull].slots;
    energy = (uint8_t)(en && (!bal || smods[en].a * (100 + prof[race].en) > smods[bal].a * (100 + prof[race].bal) * 12 / 10));
    wm = energy ? en : bal;
    for (i = 0; i < s; i++) if (hulls[hull].lay[i] == 'D') ndef++;
    memset(o->mod, 0, sizeof o->mod);
    for (i = 0; i < s; i++) {
        switch (hulls[hull].lay[i]) {
        case 'W': o->mod[i] = wm; break;
        case 'E': if (slot >= 1) o->mod[i] = eng; break;
        case 'P': o->mod[i] = energy ? rct : 0; break;
        case 'D': nd++; o->mod[i] = (shd && ndef > 1 && nd == ndef) ? shd : arm; break;
        default:
            o->mod[i] = energy ? SM_CAP : SM_AMMO;
            break;
        }
    }
}

/* the best design of this role (0 fighter, 1 destroyer, 2 cruiser) for the player's current technology; the Design
 * screen offers it as a one-button AUTO fill */
void design_auto(uint8_t role, Design *o) BANKED
{
    ai_design_make(g.player, role, o);
}

void ai_designs_refresh(void) BANKED
{
    uint8_t r, d;
    for (r = 0; r < NUM_RACES; r++) {
        if (is_human(r)) continue;
        for (d = 0; d < AI_DES; d++) ai_design_make(r, d, &ai_des[r][d]);
    }
}

/* ---- Player design management -------------------------------------------------------- */

/* Is any ship of this design alive (in a fleet) or queued for construction? */
uint8_t design_in_use(uint8_t race, uint8_t d) BANKED
{
    uint8_t i;
    for (i = 0; i < MAX_FLEETS; i++) {
        if (g.fleets[i].owner == race && g.fleets[i].n[d]) return 1;
    }
    for (i = 0; i < NUM_SYSTEMS; i++) {
        if (g.planets[i].owner == race && g.planets[i].ship == d) return 1;
    }
    return 0;
}

void design_set_defaults(void) BANKED
{
    uint8_t d;
    for (d = 0; d < NUM_SHIPS; d++) design_default(d, &g.pdes[d]);
}

/* ---- Fleet queries ---------------------------------------------------------------- */

uint8_t fleet_hull_n(const Fleet *f, uint8_t hull) BANKED
{
    uint8_t d, n = 0;
    for (d = 0; d < NUM_SHIPS; d++) if (f->n[d] && design_hull(f->owner, d) == hull) n = (uint8_t)(n + f->n[d]);
    return n;
}

uint8_t fleet_armed(const Fleet *f) BANKED
{
    uint8_t d, n = 0, h;
    for (d = 0; d < NUM_SHIPS; d++) {
        if (!f->n[d]) continue;
        h = design_hull(f->owner, d);
        if (h <= HULL_CRUISER) n = (uint8_t)(n + f->n[d]);
    }
    return n;
}

/* All empires share MAX_FLEETS fleet slots. Free slots run out in big late-game empires (lots of planets, each with ships, plus fleets in
 * transit), and then a fleet cannot be split and new ships have nowhere to appear. These two keep the slots healthy. */
uint8_t fleets_free(void) BANKED
{
    uint8_t i, n = 0;
    for (i = 0; i < MAX_FLEETS; i++) if (g.fleets[i].owner == NO_OWNER) n++;
    return n;
}

/* Merge fleets of the same owner that are in the same place doing the same thing: idle ones at one system, and ones travelling from the
 * same system to the same destination with the same arrival turn. Nothing is lost: they would stay together anyway. */
void fleets_compact(uint8_t keep) BANKED     /* keep: a fleet index that must stay as it is (the one being split), or 0xFF */
{
    uint8_t i, j, t;
    uint16_t s;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *a = &g.fleets[i];
        if (a->owner == NO_OWNER || i == keep) continue;
        for (j = (uint8_t)(i + 1); j < MAX_FLEETS; j++) {
            Fleet *f = &g.fleets[j];
            uint8_t na, nf;
            if (j == keep) continue;
            if (f->owner != a->owner || f->loc != a->loc || f->dest != a->dest || (a->dest != NO_DEST && f->eta != a->eta)) continue;
            na = fleet_total(a);
            nf = fleet_total(f);
            for (t = 0; t < NUM_SHIPS; t++) if ((uint16_t)a->n[t] + f->n[t] > 99) break;
            if (t < NUM_SHIPS) continue;                                   /* would overflow a design count: leave both */
            if (na + nf) a->ammo = (uint8_t)(((uint16_t)a->ammo * na + (uint16_t)f->ammo * nf) / (na + nf));
            for (t = 0; t < NUM_SHIPS; t++) a->n[t] = (uint8_t)(a->n[t] + f->n[t]);
            s = (uint16_t)(a->cargo + f->cargo);
            a->cargo = (s > 250) ? 250 : (uint8_t)s;
            a->wound = (uint16_t)(a->wound + f->wound);
            f->owner = NO_OWNER;
        }
    }
}

/* The computer empires never take the last few slots, so the human players can always split a fleet. */
#define AI_SLOT_RESERVE 6
uint8_t fleet_slot_ok(uint8_t owner) BANKED
{
    uint8_t n = fleets_free();
    if (n && !is_human(owner)) return n > AI_SLOT_RESERVE;
    return n != 0;
}

/* Turn an old-layout Game (32 fleet slots) sitting in g into the current layout. The fleet array sits in the middle of Game, so the rest has to move up. */
void game_widen(void) BANKED
{
    uint8_t *base = (uint8_t *)&g;
    uint16_t head = (uint16_t)((uint8_t *)&g.races - base);      /* everything up to and including the fleet array (new layout) */
    uint16_t n = (uint16_t)(sizeof(Game) - head);                 /* the tail: races ... designs, unchanged in size */
    uint16_t k;
    uint8_t i;
    for (k = n; k > 0; k--) base[head + k - 1] = base[(uint16_t)(head - (uint16_t)(MAX_FLEETS - OLD_FLEETS) * sizeof(Fleet)) + k - 1];
    for (i = OLD_FLEETS; i < MAX_FLEETS; i++) {
        uint8_t *p = (uint8_t *)&g.fleets[i];
        for (k = 0; k < sizeof(Fleet); k++) p[k] = 0;
        g.fleets[i].owner = NO_OWNER;
    }
}

