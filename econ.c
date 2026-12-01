#pragma bank 255
#include <string.h>
#include "game.h"

/* Economy, turn processing and new-game setup (the rules for fleets and combat are in game.c). */

/* ---- Tuning constants (placeholders for balancing) --------------------------- */
#define START_CREDITS 20


/* ---- Economy ----------------------------------------------------------------------------
 *
 * Every planet splits its production between five ratio bars (percent, sum 100):
 *   SHIP  builds the chosen ship type (needs a shipyard module); any number per turn
 *   DEF   builds defense bases
 *   IND   builds factories (more factories = more production, more waste)
 *   ECO   cleans waste first, then feeds the colony, then terraforms (size, atmosphere, soil),
 *         and finally boosts population growth
 *   TECH  becomes research points shared by the whole empire
 * Production that cannot be used (bases or factories at their maximum, no shipyard, ...)
 * goes to the planet's RESERVE. The reserve is spent on the module under construction, or
 * failing that on ships, at up to one extra planet's-worth of production per turn. */

#define FACT_COST   20          /* tenths of PP */
#define BASE_COST   350
#define FOOD_PER_PP 3           /* food units grown per tenth of PP the ECO bar spends */
#define TAX_DIV     12
#define WASTE_MAX   120

static const uint8_t mineral_mult[4] = { 5, 10, 15, 20 };                 /* x0.1 */
static const uint8_t nat_food[NUM_PTYPES] = { 120, 110, 70, 50, 40, 30 };   /* % of what the colony eats */
/* terraforming climbs one step at a time: lava/ice -> barren -> desert -> ocean -> terran (indexed by the current type) */
static const uint8_t next_ptype[NUM_PTYPES] = { PT_TERRAN, PT_TERRAN, PT_OCEAN, PT_BARREN, PT_DESERT, PT_BARREN };

static uint16_t food_pool[NUM_RACES];     /* surplus food available to starving colonies this turn */
static uint16_t food_carry[NUM_RACES];    /* eco-bar food grown for next turn's pool */

uint8_t mod_on(uint8_t sys, uint8_t m) BANKED
{
    Planet *p = &g.planets[sys];
    if (p->owner == NO_OWNER || !((p->mods >> m) & 1)) return 0;
    if (g.races[p->owner].broke && m != MOD_SHIPYARD && m != MOD_BANK && m != MOD_STOCK) return 0;
    return 1;
}


/* 32-bit division is very slow on the SM83; most of our values fit 16 bits, so divide those the cheap way */
static uint32_t udiv(uint32_t a, uint16_t b)
{
    uint16_t ah, q, r;
    if (!(a >> 16)) return (uint16_t)a / b;
    if (b > 255 || (a >> 24)) return a / b;
    ah = (uint16_t)(a >> 8);                     /* two short divisions instead of one long one */
    q = ah / b;
    r = (uint16_t)(ah - q * b);
    return ((uint32_t)q << 8) + (uint16_t)(((uint16_t)((uint16_t)r << 8) | (uint8_t)a) / b);
}

static uint8_t ops(uint8_t race) { return (uint8_t)(2 + tfx(race, FX_OPS)); }

uint16_t pop_cap(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint32_t c = p->max_pop;
    uint16_t w;
    if (p->owner == NO_OWNER) return p->max_pop;
    if (mod_on(sys, MOD_BIODOME)) c += 20;
    c = udiv(c * (100 + tfx(p->owner, FX_MAXPOP)), 100);
    w = (uint16_t)(p->waste / 4);
    c = (c > w) ? c - w : 0;
    if (c < 10) c = 10;
    return (uint16_t)c;
}

uint8_t fact_max(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint32_t v;
    if (p->owner == NO_OWNER) return 0;
    v = udiv((uint32_t)pop_cap(sys) * ops(p->owner), 10);
    return (v > 250) ? 250 : (uint8_t)v;
}

uint8_t fact_oper(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint32_t v;
    if (p->owner == NO_OWNER) return 0;
    v = udiv((uint32_t)p->pop * ops(p->owner), 10);
    return (v > p->fact) ? p->fact : (uint8_t)v;
}

uint16_t planet_prod(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint8_t o = p->owner;
    uint32_t pp, f;
    if (o == NO_OWNER) return 0;
    pp = udiv((uint32_t)p->pop * race_info[o].prod_mult, 20);                       /* the colonists themselves */
    f = udiv((uint32_t)fact_oper(sys) * 3 * mineral_mult[p->mineral] * race_info[o].prod_mult, 100);
    f = udiv(f * (100 + tfx(o, FX_FACT_OUT) + (mod_on(sys, MOD_ROBO) ? 25 : 0)), 100);
    pp = udiv((pp + f) * (100 + tfx(o, FX_PROD)), 100);
    if (o != g.player) pp = udiv(pp * (8 + 2 * opt.difficulty), 10);               /* easy 0.8 .. hard 1.2 */
    return (pp > 9999) ? 9999 : (uint16_t)pp;
}

static uint16_t pct_off(uint16_t v, uint8_t off)
{
    if (off > 60) off = 60;
    return (uint16_t)udiv((uint32_t)v * (100 - off), 100);
}

uint16_t fact_cost(uint8_t race) BANKED
{
    uint16_t c = pct_off(FACT_COST, tfx(race, FX_FACT_COST));
    return (c < 8) ? 8 : c;
}

uint16_t base_cost(uint8_t race) BANKED
{
    uint16_t c = pct_off(BASE_COST, tfx(race, FX_BASE_COST));
    return (race == RACE_URSARI) ? (uint16_t)(c * 7 / 10) : c;     /* cheap defense */
}

uint16_t waste_gen(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint16_t cut;
    if (p->owner == NO_OWNER) return 0;
    cut = (uint16_t)(tfx(p->owner, FX_WASTE) + (mod_on(sys, MOD_RECYCLE) ? 50 : 0));
    if (cut > 100) cut = 100;
    return (uint16_t)udiv((uint32_t)fact_oper(sys) * (100 - cut), 200);     /* half a unit per factory */
}

/* The ECO bar is forced up to whatever it takes to clean this turn's waste, taken from the other bars that
 * are not locked. Locked bars always keep exactly the value set (if nothing is left to take, waste lingers). */
static void alloc_pp(uint8_t sys, uint16_t pp, uint8_t *o)      /* pp = planet_prod(sys), passed in to save recomputing it */
{
    static const uint8_t order[4] = { SL_TECH, SL_IND, SL_DEF, SL_SHIP };
    Planet *p = &g.planets[sys];
    uint16_t gen = waste_gen(sys);
    uint8_t i, need = 0, extra, t, take;
    for (i = 0; i < NUM_SL; i++) o[i] = p->sl[i];
    if (pp && gen) {
        uint16_t n = (uint16_t)udiv((uint32_t)gen * 100 + pp - 1, pp);
        need = (n > 100) ? 100 : (uint8_t)n;
    }
    if (o[SL_ECO] >= need || ((p->lock >> SL_ECO) & 1)) return;     /* a locked ECO bar is never touched */
    extra = (uint8_t)(need - o[SL_ECO]);
    for (i = 0; i < 4 && extra; i++) {                      /* locked bars never give anything up */
        t = order[i];
        if ((p->lock >> t) & 1) continue;
        take = (o[t] < extra) ? o[t] : extra;
        o[t] = (uint8_t)(o[t] - take);
        o[SL_ECO] = (uint8_t)(o[SL_ECO] + take);
        extra = (uint8_t)(extra - take);
    }
}

void planet_alloc(uint8_t sys, uint8_t *o) BANKED
{
    alloc_pp(sys, planet_prod(sys), o);
}

/* Move one ratio bar; the difference is taken from / given to the other unlocked bars. Returns 1 if changed. */
uint8_t slider_set(uint8_t sys, uint8_t row, uint8_t pct) BANKED
{
    Planet *p = &g.planets[sys];
    int16_t diff;
    uint8_t k, i, avail = 0, rem, t;

    if ((p->lock >> row) & 1) return 0;
    if (pct > 100) pct = 100;
    diff = (int16_t)pct - (int16_t)p->sl[row];
    if (!diff) return 0;
    if (diff > 0) {
        for (k = 1; k < NUM_SL; k++) {
            i = (uint8_t)((row + k) % NUM_SL);
            if (!((p->lock >> i) & 1)) avail = (uint8_t)(avail + p->sl[i]);
        }
        if ((uint8_t)diff > avail) diff = avail;
        if (!diff) return 0;
        p->sl[row] = (uint8_t)(p->sl[row] + diff);
        rem = (uint8_t)diff;
        for (k = 1; k < NUM_SL && rem; k++) {
            i = (uint8_t)((row + k) % NUM_SL);
            if ((p->lock >> i) & 1) continue;
            t = (p->sl[i] < rem) ? p->sl[i] : rem;
            p->sl[i] = (uint8_t)(p->sl[i] - t);
            rem = (uint8_t)(rem - t);
        }
    } else {
        for (k = 1; k < NUM_SL; k++) {
            i = (uint8_t)((row + k) % NUM_SL);
            if (!((p->lock >> i) & 1)) break;
        }
        if (k >= NUM_SL) return 0;                         /* everything else is locked */
        p->sl[row] = (uint8_t)(p->sl[row] + diff);
        p->sl[i] = (uint8_t)(p->sl[i] - diff);
    }
    return 1;
}

/* ---- Food, terraforming ------------------------------------------------------------------------ */

static uint16_t food_nat(uint8_t sys)           /* food the planet grows by itself, in units (1 per tenth of pop eaten) */
{
    Planet *p = &g.planets[sys];
    uint16_t pct = (uint16_t)(nat_food[p->type] + tfx(p->owner, FX_FOOD));
    uint8_t soil = (uint8_t)((p->terra >> 2) & 3);
    if (mod_on(sys, MOD_HYDRO)) pct += 30;
    if (mod_on(sys, MOD_SOIL)) pct += 20;
    if (soil) pct = (uint16_t)(pct + (soil == 2 ? 30 : 10));
    return (uint16_t)udiv((uint32_t)p->pop * pct, 100);
}

uint8_t planet_food(uint8_t sys, int16_t *delta) BANKED
{
    Planet *p = &g.planets[sys];
    if (delta) *delta = (int16_t)((int16_t)food_nat(sys) - (int16_t)p->pop);
    if (p->flags & PF_STARVE) return 3;
    if (p->flags & PF_IMPORT) return 2;
    if (p->flags & PF_ECOFED) return 1;
    return 0;
}

uint8_t planet_habit(uint8_t sys) BANKED       /* natural food %, a measure of how livable the world is */
{
    return nat_food[g.planets[sys].type];
}

uint8_t terra_task(uint8_t sys, uint16_t *cost) BANKED
{
    Planet *p = &g.planets[sys];
    uint8_t size = (uint8_t)(p->terra & 3), soil = (uint8_t)((p->terra >> 2) & 3);
    uint8_t ts = tfx(p->owner, FX_TERRA);
    if (size < ts && size < 3) { *cost = (uint16_t)(400 + 300 * size); return 1; }
    if (mod_on(sys, MOD_ATMOS) && next_ptype[p->type] != p->type) { *cost = 600; return 2; }
    if (mod_on(sys, MOD_SOIL) && soil < 2 && (soil == 0 || ts >= 2)) { *cost = (uint16_t)(500 + 300 * soil); return 3; }
    return 0;
}

static void terra_apply(Planet *p, uint8_t task)
{
    if (task == 1) { p->max_pop = (uint16_t)(p->max_pop + 10); p->terra++; }
    else if (task == 2) p->type = next_ptype[p->type];
    else p->terra = (uint8_t)(p->terra + 4);
}

uint16_t planet_growth(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint32_t num;
    uint16_t bonus, cap;
    uint8_t soil;
    if (p->owner == NO_OWNER) return 0;
    cap = pop_cap(sys);
    if (p->pop >= cap || !cap) return 0;
    soil = (uint8_t)((p->terra >> 2) & 3);
    bonus = (uint16_t)(tfx(p->owner, FX_GROWTH) + (mod_on(sys, MOD_CLONE) ? 30 : 0) +
                       (mod_on(sys, MOD_SOIL) ? 15 : 0) + soil * 10);
    num = (uint32_t)p->pop * (uint32_t)(cap - p->pop);
    num *= race_info[p->owner].growth;
    num *= (uint32_t)(100 + bonus);
    return (uint16_t)(num / ((uint32_t)cap * 200));
}

/* ---- Planet setup ------------------------------------------------------------------------------ */

void init_colony(uint8_t sys, uint8_t owner, uint16_t pop) BANKED
{
    Planet *p = &g.planets[sys];
    p->owner = owner;
    p->pop = pop;
    p->pop_acc = 0;
    p->bases = 0;
    p->fact = 0;
    p->waste = 0;
    p->sl[SL_SHIP] = 0; p->sl[SL_DEF] = 0; p->sl[SL_IND] = 60; p->sl[SL_ECO] = 20; p->sl[SL_TECH] = 20;
    p->lock = 0;
    p->ship = SH_FIGHTER;
    p->reloc = NO_DEST;
    p->flags = 0;
    p->mod_build = NO_MOD;
    p->rethink = 1;
    p->sprog = p->dprog = p->iprog = p->eprog = p->reserve = p->mprog = 0;
    p->mods = 0;
}

uint8_t mod_can_build(uint8_t sys, uint8_t m) BANKED
{
    Planet *p = &g.planets[sys];
    if (p->owner == NO_OWNER || ((p->mods >> m) & 1)) return 0;
    return (uint8_t)((mods_unlocked(p->owner) >> m) & 1);
}

void mod_start(uint8_t sys, uint8_t m) BANKED
{
    Planet *p = &g.planets[sys];
    if (p->mod_build != m) { p->reserve = (uint16_t)(p->reserve + p->mprog); p->mprog = 0; }   /* progress goes back to the reserve */
    p->mod_build = m;
}

uint8_t ship_eta(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint8_t pct[NUM_SL];
    uint16_t cost, per, left, t, pp;
    if (p->owner == NO_OWNER || !mod_on(sys, MOD_SHIPYARD) || !ship_unlocked(p->owner, p->ship)) return 0;
    pp = planet_prod(sys);
    alloc_pp(sys, pp, pct);
    per = (uint16_t)udiv((uint32_t)pp * pct[SL_SHIP], 100);
    if (!per) return 0;
    cost = ship_cost(p->owner, p->ship);
    left = (p->sprog >= cost) ? 0 : (uint16_t)(cost - p->sprog);
    t = (uint16_t)((left + per - 1) / per);
    if (t < 1) t = 1;
    return (t > 99) ? 99 : (uint8_t)t;
}

/* ---- Credits and research -------------------------------------------------------------------------- */

static uint16_t fleet_upkeep(uint8_t race)
{
    uint8_t i, t;
    uint32_t total = 0, cap;
    uint16_t cnt[NUM_SHIPS];                      /* ships per design first, then one dstat() per design (not per fleet: v1.5 speed-up) */
    memset(cnt, 0, sizeof cnt);
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != race) continue;
        for (t = 0; t < NUM_SHIPS; t++) cnt[t] = (uint16_t)(cnt[t] + f->n[t]);
    }
    for (t = 0; t < NUM_SHIPS; t++) {
        if (cnt[t]) { DStat ds; dstat(race, t, &ds); total += (uint32_t)cnt[t] * ds.cost; }
    }
    /* Each planet supports a fleet for free up to a point; beyond that the upkeep triples. A big fleet on a
     * shrinking empire soon cannot be paid for (see desertion in game_end_turn). */
    cap = (uint32_t)systems_owned(race) * SUPPLY_PER_PLANET;
    if (total > cap) total = cap + (total - cap) * 3;
    total /= 900;
    return (total > 9999) ? 9999 : (uint16_t)total;
}

void credits_parts(uint8_t race, uint16_t *tax, uint16_t *trade, uint16_t *upk) BANKED
{
    uint8_t i, m;
    uint32_t t = 0;
    uint16_t tr = 0, u = fleet_upkeep(race);
    for (i = 0; i < NUM_SYSTEMS; i++) {
        Planet *pl = &g.planets[i];
        if (pl->owner != race) continue;
        t += pl->pop / TAX_DIV;
        if (mod_on(i, MOD_BANK)) tr = (uint16_t)(tr + 4);
        if (mod_on(i, MOD_STOCK)) tr = (uint16_t)(tr + 8);
        for (m = 0; m < NUM_MODS; m++) if ((pl->mods >> m) & 1) u = (uint16_t)(u + mod_upkeep(m));
    }
    t = udiv(t * (100 + tfx(race, FX_CREDITS)), 100);
    *tax = (uint16_t)t;
    *trade = tr;
    *upk = u;
}

int16_t credits_income(uint8_t race) BANKED
{
    uint16_t t, p, u;
    credits_parts(race, &t, &p, &u);
    return (int16_t)((int16_t)(t + p) - (int16_t)u);
}

uint16_t planet_rp(uint8_t sys) BANKED
{
    Planet *p = &g.planets[sys];
    uint8_t pct[NUM_SL];
    uint32_t rp;
    uint16_t pp;
    if (p->owner == NO_OWNER) return 0;
    pp = planet_prod(sys);
    alloc_pp(sys, pp, pct);
    rp = udiv((uint32_t)pp * pct[SL_TECH], 100);
    rp = udiv(rp * (100 + tfx(p->owner, FX_RP) + (mod_on(sys, MOD_LAB) ? 40 : 0)), 100);
    return (uint16_t)rp;
}

uint16_t rp_income(uint8_t race) BANKED
{
    uint8_t i;
    uint16_t rp = 0;
    for (i = 0; i < NUM_SYSTEMS; i++) {
        if (g.planets[i].owner == race) rp = (uint16_t)(rp + planet_rp(i));
    }
    if (race == RACE_SSKAR) rp = (uint16_t)(rp * 7 / 10);     /* weak at research */
    return rp;
}

/* ---- Turn processing ------------------------------------------------------------------------------- */

/* A transport leaving for a relocation target takes a load of colonists with it: 1.0 pop per ship while the
 * planet can spare it (a colony keeps at least 1.0). */
static void load_transport(Planet *p, Fleet *f)
{
    uint16_t avail = (p->pop > 10) ? (uint16_t)(p->pop - 10) : 0, take = (avail < 10) ? avail : 10;
    if (!take || (uint16_t)(f->cargo + take) > 250) return;
    p->pop = (uint16_t)(p->pop - take);
    f->cargo = (uint8_t)(f->cargo + take);
}

/* A new ship appears in orbit, or sets off for the planet's relocation target. */
static void spawn_ship(uint8_t sys, uint8_t type)
{
    Planet *p = &g.planets[sys];
    uint8_t o = p->owner, i, slot = 0xFF, d, spd, eta, tr = (uint8_t)(design_hull(o, type) == HULL_TRANSPORT);

    if (p->reloc != NO_DEST && (p->reloc == sys || g.planets[p->reloc].owner != o)) p->reloc = NO_DEST;
    if (p->reloc == NO_DEST) { add_ship(o, sys, type); return; }
    spd = ship_speed(o, type);
    d = sys_dist(sys, p->reloc);
    eta = (uint8_t)((d + spd - 1) / spd);
    if (!eta) eta = 1;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner == NO_OWNER) { if (slot == 0xFF) slot = i; continue; }
        if (f->owner == o && f->loc == sys && f->dest == p->reloc && f->eta == eta) {
            if (f->n[type] < 99) { f->n[type]++; if (tr) load_transport(p, f); }
            return;
        }
    }
    if (slot == 0xFF || !fleet_slot_ok(o)) { add_ship(o, sys, type); return; }
    {
        Fleet *f = &g.fleets[slot];
        memset(f, 0, sizeof *f);
        f->owner = o;
        f->loc = sys;
        f->dest = p->reloc;
        f->eta = eta;
        f->ammo = 100;
        f->n[type] = 1;
        if (tr) load_transport(p, f);
    }
}

static void to_reserve(Planet *p, uint16_t v)
{
    uint32_t r = (uint32_t)p->reserve + v;
    p->reserve = (r > 9999) ? 9999 : (uint16_t)r;
}

static void tick_planet(uint8_t i)
{
    Planet *p = &g.planets[i];
    RaceState *rs;
    uint8_t o, pct[NUM_SL], k, built, task;
    uint16_t pp, part[NUM_SL], used, cost, cap, tc, nat, deficit, x, eco, stock, clean, lim, take;
    uint32_t acc;

    if (p->owner == NO_OWNER) return;
    o = p->owner;
    rs = &g.races[o];

    /* this turn's production, split by the ratio bars (rounding leftovers go to SHIP) */
    pp = planet_prod(i);
    alloc_pp(i, pp, pct);
    used = 0;
    for (k = 0; k < NUM_SL; k++) { part[k] = (uint16_t)udiv((uint32_t)pp * pct[k], 100); used = (uint16_t)(used + part[k]); }
    part[SL_SHIP] = (uint16_t)(part[SL_SHIP] + (pp - used));

    /* ECO bar: 1. waste  2. food  3. terraforming  4. growth */
    eco = part[SL_ECO];
    stock = (uint16_t)(p->waste + waste_gen(i));
    clean = (eco < stock) ? eco : stock;
    stock = (uint16_t)(stock - clean);
    eco = (uint16_t)(eco - clean);
    p->waste = (stock > WASTE_MAX) ? WASTE_MAX : (uint8_t)stock;
    p->flags = (uint8_t)(p->flags & ~(PF_STARVE | PF_IMPORT | PF_ECOFED | PF_WASTE));
    if (stock) p->flags |= PF_WASTE;

    nat = food_nat(i);
    deficit = (p->pop > nat) ? (uint16_t)(p->pop - nat) : 0;
    if (deficit && eco) {
        x = (uint16_t)((deficit + FOOD_PER_PP - 1) / FOOD_PER_PP);
        if (x > eco) x = eco;
        eco = (uint16_t)(eco - x);
        deficit = (deficit > x * FOOD_PER_PP) ? (uint16_t)(deficit - x * FOOD_PER_PP) : 0;
        p->flags |= PF_ECOFED;
    }
    if (deficit && food_pool[o]) {
        take = (deficit < food_pool[o]) ? deficit : food_pool[o];
        food_pool[o] = (uint16_t)(food_pool[o] - take);
        deficit = (uint16_t)(deficit - take);
        p->flags |= PF_IMPORT;
    }
    if (deficit) {                                             /* starving: the population shrinks */
        uint16_t loss = (uint16_t)(1 + deficit / 20);
        p->flags |= PF_STARVE;
        p->pop = (p->pop > loss + 5) ? (uint16_t)(p->pop - loss) : 5;
    }

    if (eco) {
        task = terra_task(i, &tc);
        if (task) {
            p->eprog = (uint16_t)(p->eprog + eco);
            eco = 0;
            while (task && p->eprog >= tc) {
                p->eprog = (uint16_t)(p->eprog - tc);
                terra_apply(p, task);
                if (o == g.player) {
                    if (task == 2) { strcpy(ev_text, ""); strncat(ev_text, sys_name[i], 7); strcat(ev_text, " NOW "); strncat(ev_text, ptype_name[p->type], 6); }   /* the world has climbed a step: its picture changes too */
                    else { strcpy(ev_text, task == 1 ? "TERRAFORMED " : "SOIL ENRICHED "); strncat(ev_text, sys_name[i], 7); }
                }
                task = terra_task(i, &tc);
            }
            if (!task) { eco = p->eprog; p->eprog = 0; }
        }
    }

    /* population growth, helped by whatever the ECO bar had left over */
    cap = pop_cap(i);
    acc = (uint32_t)p->pop_acc + planet_growth(i) + (uint32_t)eco * 8;
    if (p->flags & PF_STARVE) acc = 0;
    while (acc >= 100 && p->pop < cap) { p->pop++; acc -= 100; }
    p->pop_acc = (p->pop >= cap) ? 0 : (uint8_t)acc;
    if (p->pop > cap) p->pop = (uint16_t)(p->pop - (p->pop - cap + 9) / 10);
    if (eco && !deficit) food_carry[o] = (uint16_t)(food_carry[o] + eco * FOOD_PER_PP / 2);

    /* DEF bar: bases */
    cost = base_cost(o);
    if (p->bases < MAX_BASES) {
        p->dprog = (uint16_t)(p->dprog + part[SL_DEF]);
        while (p->dprog >= cost && p->bases < MAX_BASES) { p->dprog = (uint16_t)(p->dprog - cost); p->bases++; p->rethink = 1; }
    } else {
        to_reserve(p, part[SL_DEF]);
    }
    if (p->bases >= MAX_BASES && p->dprog) { to_reserve(p, p->dprog); p->dprog = 0; }

    /* IND bar: factories (more than the colony can run are allowed, up to what a full colony could) */
    cost = fact_cost(o);
    k = fact_max(i);
    if (p->fact < k) {
        p->iprog = (uint16_t)(p->iprog + part[SL_IND]);
        while (p->iprog >= cost && p->fact < k) { p->iprog = (uint16_t)(p->iprog - cost); p->fact++; }
    } else {
        to_reserve(p, part[SL_IND]);
    }
    if (p->fact >= k && p->iprog) { to_reserve(p, p->iprog); p->iprog = 0; }

    /* reserve: module first, otherwise ships */
    if (p->reserve) {
        lim = (pp > 10) ? pp : 10;
        take = (p->reserve < lim) ? p->reserve : lim;
        if (p->mod_build != NO_MOD) {
            p->reserve = (uint16_t)(p->reserve - take);
            p->mprog = (uint16_t)(p->mprog + take);
            cost = mod_cost(p->mod_build);
            if (p->mprog >= cost) {
                char nm[16];
                p->mprog = (uint16_t)(p->mprog - cost);
                to_reserve(p, p->mprog);
                p->mprog = 0;
                p->mods = (uint16_t)(p->mods | (1u << p->mod_build));
                if (o == g.player) { mod_info(p->mod_build, nm, 0, 0, 0, 0); strcpy(ev_text, nm); strncat(ev_text, " BUILT", 6); }
                p->mod_build = NO_MOD;
                p->rethink = 1;
            }
        } else if (mod_on(i, MOD_SHIPYARD) && ship_unlocked(o, p->ship)) {
            p->reserve = (uint16_t)(p->reserve - take);
            part[SL_SHIP] = (uint16_t)(part[SL_SHIP] + take);
        }
    }

    /* SHIP bar */
    if (mod_on(i, MOD_SHIPYARD) && ship_unlocked(o, p->ship)) {
        cost = ship_cost(o, p->ship);
        p->sprog = (uint16_t)(p->sprog + part[SL_SHIP]);
        built = 0;
        while (p->sprog >= cost && built < 8) {
            uint16_t fee = (uint16_t)(cost / 75);
            if (rs->credits < fee) { to_reserve(p, (uint16_t)(p->sprog - cost)); p->sprog = cost; break; }   /* can't pay: ship waits */
            rs->credits = (uint16_t)(rs->credits - fee);
            p->sprog = (uint16_t)(p->sprog - cost);
            spawn_ship(i, p->ship);
            built++;
            p->rethink = 1;
        }
        if (built == 8 && p->sprog > cost) { to_reserve(p, (uint16_t)(p->sprog - cost)); p->sprog = cost; }
    } else {
        to_reserve(p, part[SL_SHIP]);
    }

    if (mod_on(i, MOD_SCANNER)) explore_around(o, i, 6);
}

static void desert(uint8_t r);

void turn_tick(void) BANKED
{
    prog_n++;
    if (progress_hook) progress_hook();
}

void game_end_turn(void) BANKED
{
    uint8_t i, r, idx, diplo_center = 0;
    uint16_t tax, trade, upk;
    char nm[20];

    g.turn++;
    if (fleets_free() < 8) fleets_compact(0xFF);            /* keep fleet slots from running out in big empires */
    prog_n = 0; prog_total = 8;
    for (r = 0; r < NUM_RACES; r++) if (r != g.player && systems_owned(r)) prog_total++;
    turn_tick();
    fx_refresh();
    repair_fleets();
    move_fleets();
    turn_tick();
    resolve_battles();
    turn_tick();
    bombard_planets();
    turn_tick();
    ai_turn();

    /* food: surplus from self-sufficient colonies (and last turn's eco-bar crops) feeds hungry ones */
    for (r = 0; r < NUM_RACES; r++) { food_pool[r] = food_carry[r]; food_carry[r] = 0; }
    for (i = 0; i < NUM_SYSTEMS; i++) {
        Planet *p = &g.planets[i];
        uint16_t nat;
        if (p->owner == NO_OWNER) continue;
        nat = food_nat(i);
        if (nat > p->pop) food_pool[p->owner] = (uint16_t)(food_pool[p->owner] + nat - p->pop);
        if (p->owner == g.player && mod_on(i, MOD_DIPLO)) diplo_center = 1;
    }
    for (i = 0; i < NUM_SYSTEMS; i++) { tick_planet(i); if ((i & 15) == 15) turn_tick(); }

    for (r = 0; r < NUM_RACES; r++) {
        RaceState *rs = &g.races[r];
        if (!systems_owned(r)) continue;

        /* income, then upkeep (ships and modules) */
        credits_parts(r, &tax, &trade, &upk);
        rs->credits = (uint16_t)(rs->credits + tax + trade);
        if (rs->credits >= upk) { rs->credits = (uint16_t)(rs->credits - upk); }
        else { rs->credits = 0; rs->broke = 1; desert(r); }
        if (rs->broke && rs->credits >= 10) rs->broke = 0;
        if (rs->credits > 9999) rs->credits = 9999;   /* display width / uint16 safety */

        /* research */
        idx = tech_research(r);
        if (idx != 0xFF && r == g.player) {
            tech_name(idx, nm);
            strcpy(ev_text, "NEW ");
            strncat(ev_text, nm, 16);
        }

        if (r != g.player && (g.turn & 3) == 0) {     /* tempers drift back toward the race's nature */
            if (rs->attitude < ai_temper(r)) rs->attitude++;
            else if (rs->attitude > ai_temper(r) && rs->rel != REL_PEACE && rs->rel != REL_ALLIED) rs->attitude--;
        }
        if (r != g.player && (g.turn % 10) == 0 && rs->rel >= REL_PEACE && rs->attitude < 100) rs->attitude++;
        if (r != g.player && ((g.met >> r) & 1)) {      /* diplomacy tech and the diplomatic center */
            if (diplo_center && (g.turn % 5) == 0) att_add(r, 1);
            if (tfx(g.player, FX_DIPLO) && (g.turn % 6) == 0) att_add(r, (int8_t)tfx(g.player, FX_DIPLO));
        }
    }
    civ_review();
    enc_update();
    if (g.win != WIN_CONQUEST && g.turn % COUNCIL_EVERY == 0) g.council = 1;
}

/* The attitude drift of game_end_turn for the current human's point of view (link games run it once per human). */
void diplo_drift(void) BANKED
{
    uint8_t r, i, diplo_center = 0;
    for (i = 0; i < NUM_SYSTEMS; i++) if (g.planets[i].owner == g.player && mod_on(i, MOD_DIPLO)) diplo_center = 1;
    for (r = 0; r < NUM_RACES; r++) {
        RaceState *rs = &g.races[r];
        if (!systems_owned(r) || is_human(r)) continue;
        if ((g.turn & 3) == 0) {
            if (rs->attitude < ai_temper(r)) rs->attitude++;
            else if (rs->attitude > ai_temper(r) && rs->rel != REL_PEACE && rs->rel != REL_ALLIED) rs->attitude--;
        }
        if ((g.turn % 10) == 0 && rs->rel >= REL_PEACE && rs->attitude < 100) rs->attitude++;
        if ((g.met >> r) & 1) {
            if (diplo_center && (g.turn % 5) == 0) att_add(r, 1);
            if (tfx(g.player, FX_DIPLO) && (g.turn % 6) == 0) att_add(r, (int8_t)tfx(g.player, FX_DIPLO));
        }
    }
}

/* No pay: when the empire cannot cover its upkeep a tenth of its warships walk off every turn. */
static void desert(uint8_t r)
{
    uint8_t i, t, lost = 0;
    if (!fleet_upkeep(r)) return;
    for (i = 0; i < MAX_FLEETS; i++) {
        Fleet *f = &g.fleets[i];
        if (f->owner != r) continue;
        for (t = 0; t < NUM_SHIPS; t++) {
            uint8_t d;
            if (design_hull(r, t) > HULL_CRUISER) continue;      /* only warships desert */
            d = (uint8_t)((f->n[t] + 9) / 10);
            f->n[t] = (uint8_t)(f->n[t] - d);
            lost = (uint8_t)(lost + d);
        }
        if (!fleet_total(f)) f->owner = NO_OWNER;
    }
    if (lost && r == g.player) strcpy(ev_text, "NO PAY: SHIPS LEAVE");
}

/* ---- New game -------------------------------------------------------------------------------------- */

static void found_colony(uint8_t sys, uint8_t race)
{
    Planet *p = &g.planets[sys];
    init_colony(sys, race, 40);
    if (nat_food[p->type] < 100) p->type = PT_TERRAN;        /* home worlds can feed themselves */
    p->bases = 1;
    p->fact = 8;
    if (p->max_pop < 100) p->max_pop = 100;     /* home worlds are decent */
    p->sl[SL_SHIP] = 35; p->sl[SL_DEF] = 0; p->sl[SL_IND] = 40; p->sl[SL_ECO] = 10; p->sl[SL_TECH] = 15;
    p->mods = (uint16_t)(1u << MOD_SHIPYARD);
    explore_around(race, sys, 5);
    add_ship(race, sys, SH_FIGHTER);
    add_ship(race, sys, SH_FIGHTER);
    add_ship(race, sys, SH_SCOUT);
    add_ship(race, sys, SH_COLONIZER);
}

void game_new(uint8_t player_race) BANKED
{
    uint8_t i, r, k = 1;

    memset(&g, 0, sizeof g);
    g.player = player_race;
    design_set_defaults();
    memset(&ord, 0, sizeof ord);
    memset(food_pool, 0, sizeof food_pool);
    memset(food_carry, 0, sizeof food_carry);
    ev_text[0] = 0;
    g.turn = 1;
    g.player = player_race;
    g.map = ng.map;
    g.opps = ng.opps;
    g.rich = ng.rich;
    g.win = ng.win;
    g.size = ng.size;
    g.nsys = size_systems[ng.size];
    g.seed = ng.seed ? ng.seed : (uint16_t)(sys_time ^ ((uint16_t)DIV_REG << 8) ^ 0x6C1Fu);
    if (g.seed == 0) g.seed = 1;
    map_build();

    for (i = 0; i < MAX_FLEETS; i++) g.fleets[i].owner = NO_OWNER;
    for (i = 0; i < NUM_SYSTEMS; i++) {
        g.planets[i].owner = NO_OWNER;
        g.planets[i].reloc = NO_DEST;
        g.planets[i].mod_build = NO_MOD;
        g.planets[i].ship = SH_FIGHTER;
        g.planets[i].rethink = 1;
    }
    map_fill_planets();
    for (r = 0; r < NUM_RACES; r++) {
        g.races[r].rel = REL_NEUTRAL;
        g.races[r].attitude = (r == player_race) ? ai_base[r] : ai_temper(r);
        g.races[r].credits = START_CREDITS;
        g.races[r].rcat = 0xFF;
    }

    found_colony(map_home(0), player_race);
    g.inplay = (uint8_t)(1 << player_race);
    if (mp_peer != 0xFF) { found_colony(map_home(k++), mp_peer); g.inplay = (uint8_t)(g.inplay | (1 << mp_peer)); }
    {   /* the rivals are a seeded draw from the other races: you never know who is out there */
        uint8_t pool[NUM_RACES], np = 0, j;
        uint16_t s = g.seed;
        for (r = 0; r < NUM_RACES; r++) if (r != player_race && r != mp_peer) pool[np++] = r;
        for (i = (uint8_t)(np - 1); i > 0; i--) {
            s = (uint16_t)(s * 25173u + 13849u);
            j = (uint8_t)((s >> 8) % (i + 1));
            r = pool[i]; pool[i] = pool[j]; pool[j] = r;
        }
        if (g.opps > np) g.opps = np;
        for (i = 0; i < g.opps; i++) {
            found_colony(map_home(k++), pool[i]);
            g.inplay = (uint8_t)(g.inplay | (1 << pool[i]));
        }
    }
    memset(g.arel, 0xFF, sizeof g.arel);
    g.sel = map_home(0);
    fx_refresh();
}
