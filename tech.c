#pragma bank 255
#include <string.h>
#include "game.h"
#include "gfx.h"

/*
 * Technology and modules.
 *
 * Four categories (CONSTRUCTION, PLANETOLOGY, STARSHIPS, COMPUTERS), eight tiers each.
 * Every tier offers TWO technologies and an empire can research only one of them; the other
 * one has to be traded for or gifted by another race. Research points from every planet's
 * TECH bar go into the one technology currently being researched.
 *
 * Each tech has one effect (fx, val). Effects are summed per race into a cache (tfx()).
 * Some techs unlock a planet module (FX_UNLOCK, val = module id).
 *
 * This file is banked: other banks must go through the accessor functions (they copy
 * text into caller buffers) instead of reading the tables.
 */

typedef struct { const char *name; uint8_t fx; uint8_t val; uint8_t smod; } Tech;   /* smod: ship module it unlocks (SM_*), 0 = none */

/* index = category*16 + tier*2 + option */
static const Tech techs[NUM_TECH] = {
    /* CONSTRUCTION */
    { "ASSEMBLY LINES",   FX_FACT_OUT, 10 }, { "COMPOSITE ARMOR",  FX_SMOD, 0, SM_COMPOSITE },
    { "ROBOTIC ARMS",     FX_OPS, 1 },       { "ROBO FACTORIES",   FX_UNLOCK, MOD_ROBO },
    { "WASTE SCRUBBERS",  FX_WASTE, 30 },    { "MODULAR HULLS",    FX_SHIP_COST, 15 },
    { "NANO ASSEMBLY",    FX_FACT_COST, 25 },{ "DEFENSE GRID",     FX_BASE_COST, 25 },
    { "FUSION CORES",     FX_FACT_OUT, 15, SM_FUSIONRC }, { "RECYCLER PLANT",  FX_UNLOCK, MOD_RECYCLE },
    { "AUTO DOCKYARDS",   FX_SHIP_COST, 15 },{ "PLANET SHIELD",    FX_UNLOCK, MOD_SHIELD },
    { "MOLECULAR FAB",    FX_OPS, 1 },       { "ADAMANTIUM",       FX_SMOD, 0, SM_ADAMANT },
    { "ZERO WASTE",       FX_WASTE, 50 },    { "AUTOREPAIR",       FX_SMOD, 0, SM_REPAIR },
    /* PLANETOLOGY */
    { "SOIL ENRICHMENT",  FX_FOOD, 15 },     { "GENE SPLICING",    FX_GROWTH, 15 },
    { "BIODOMES",         FX_UNLOCK, MOD_BIODOME }, { "HYDROPONICS", FX_UNLOCK, MOD_HYDRO },
    { "TERRAFORMING",     FX_TERRA, 1 },     { "ECO RESTORATION",  FX_WASTE, 25 },
    { "ATMOS GENERATOR",  FX_UNLOCK, MOD_ATMOS }, { "CLONING LABS", FX_UNLOCK, MOD_CLONE },
    { "ADVANCED FARMING", FX_FOOD, 25 },     { "HAPPY COLONISTS",  FX_PROD, 8 },
    { "SOIL ENRICHERS",   FX_UNLOCK, MOD_SOIL }, { "GENETIC ADAPT", FX_GROWTH, 25 },
    { "ADV TERRAFORM",    FX_TERRA, 1 },     { "CLIMATE CONTROL",  FX_FOOD, 20 },
    { "GAIA ENGINEERING", FX_TERRA, 1 },     { "BIOSPHERES",       FX_MAXPOP, 15 },
    /* STARSHIPS */
    { "ION THRUSTERS",    FX_SMOD, 0, SM_ION },     { "PULSE LASERS",     FX_SMOD, 0, SM_PULSE },
    { "DEFLECTORS",       FX_SMOD, 0, SM_DEFLECT },      { "MISSILE BAYS",     FX_SMOD, 0, SM_MISSILE },
    { "FUSION DRIVES",    FX_SMOD, 0, SM_FUSIONDRV },     { "TITANIUM PLATING", FX_SMOD, 0, SM_TITANIUM },
    { "PHASOR ARRAYS",    FX_SMOD, 0, SM_PHASOR },      { "ADV SHIELDS",      FX_SMOD, 0, SM_ADVSHD },
    { "WARP DRIVES",      FX_SMOD, 0, SM_WARP },     { "REACTIVE ARMOR",   FX_SMOD, 0, SM_REACTIVE },
    { "PLASMA CANNONS",   FX_SMOD, 0, SM_PLASMA },      { "INERTIAL FIELDS",  FX_SMOD, 0, SM_INERTIAL },
    { "ANTIMATTER",       FX_SMOD, 0, SM_ANTIMAT },      { "NEUTRONIUM",       FX_SMOD, 0, SM_NEUTRON },
    { "HYPERDRIVE",       FX_SMOD, 0, SM_HYPER },     { "ZERO POINT",       FX_SMOD, 0, SM_ZEROPT },
    /* COMPUTERS */
    { "BATTLE COMPUTER",  FX_SMOD, 0, SM_TARGET },      { "ROBOTIC CONTROL",  FX_OPS, 1 },
    { "BANKING NETWORK",  FX_UNLOCK, MOD_BANK }, { "DEEP SCANNER", FX_UNLOCK, MOD_SCANNER },
    { "ECM JAMMERS",      FX_SMOD, 0, SM_ECM },      { "DIPLO NETWORK",    FX_UNLOCK, MOD_DIPLO },
    { "RESEARCH NETS",    FX_RP, 15 },       { "INFO EXCHANGE",    FX_DIPLO, 1 },
    { "STOCK EXCHANGE",   FX_UNLOCK, MOD_STOCK }, { "NEURAL LINK", FX_OPS, 1, SM_NEURAL },
    { "RESEARCH LABS",    FX_UNLOCK, MOD_LAB }, { "STELLAR SCAN",  FX_SCAN, 2 },
    { "AI CORE",          FX_RP, 25 },       { "TRADE NETWORK",    FX_CREDITS, 25 },
    { "SENTIENT NET",     FX_RP, 30 },       { "MASTER COMPUTER",  FX_PROD, 10 }
};

static const char *const fx_label[NUM_FX] = {
    "", "FACT OUTPUT", "FACTORY COST", "SHIP COST", "BASE COST", "FACT WASTE", "FACTORY OPS",
    "SHIP ARMOR", "DAMAGE TAKEN", "ATTACK", "SHIP SPEED", "POP GROWTH", "FOOD OUTPUT",
    "TERRAFORM", "PRODUCTION", "RESEARCH", "TAX INCOME", "SCAN RANGE", "DIPLOMACY",
    "MAX POP", "", ""
};
/* 1 = percent, 0 = plain number; bit 1 (value 2) = shown as a reduction */
static const uint8_t fx_kind[NUM_FX] = {
    0, 1, 3, 3, 3, 3, 0, 1, 3, 1, 0, 1, 1, 0, 1, 1, 1, 0, 0, 1, 0, 0
};

typedef struct { const char *name; const char *l1; const char *l2; uint16_t cost; uint8_t upkeep; } ModInfo;
static const ModInfo mods[NUM_MODS] = {
    { "SHIPYARD",     "BUILDS SHIPS HERE.",   "NEEDED FOR THE BAR.", 400, 1 },
    { "BIODOME",      "+2.0 MAX POPULATION", "",                    350, 1 },
    { "HYDROPONICS",  "+30% FOOD OUTPUT.",    "",                    300, 1 },
    { "ATMOS GEN",    "ECO BAR CAN CHANGE",   "THE CLIMATE.",        600, 2 },
    { "SOIL ENRICH",  "+20% FOOD, +GROWTH.",  "ECO BAR MAKES GAIA.", 500, 2 },
    { "BANK",         "+4 CREDITS A TURN.",   "",                    400, 1 },
    { "STOCK MARKET", "+8 CREDITS A TURN.",   "",                    700, 1 },
    { "DIPLO CENTER", "EMPIRES LIKE YOU",     "A LITTLE MORE.",      500, 1 },
    { "ROBO FACTORY", "+25% FACTORY OUTPUT", "",                    600, 1 },
    { "RECYCLER",     "HALVES POLLUTION.",    "",                    450, 1 },
    { "SCANNER",      "SEES 6 TILES AROUND", "",                    400, 1 },
    { "RESEARCH LAB", "+40% RESEARCH HERE","",                    500, 1 },
    { "PLNT SHIELD",  "-30% DAMAGE HERE.",    "",                    600, 1 },
    { "CLONE LAB",    "+30% POP GROWTH.",     "",                    550, 1 }
};

void mod_info(uint8_t m, char *name, char *l1, char *l2, uint16_t *cost, uint8_t *upkeep) BANKED
{
    if (m >= NUM_MODS) m = 0;
    if (name) strcpy(name, mods[m].name);
    if (l1) strcpy(l1, mods[m].l1);
    if (l2) strcpy(l2, mods[m].l2);
    if (cost) *cost = mods[m].cost;
    if (upkeep) *upkeep = mods[m].upkeep;
}
uint16_t mod_cost(uint8_t m) BANKED { return mods[m].cost; }
uint8_t  mod_upkeep(uint8_t m) BANKED { return mods[m].upkeep; }

/* ---- Effect cache ---------------------------------------------------------------------- */

static uint8_t  fxc[NUM_RACES][NUM_FX];
static uint16_t unl[NUM_RACES];
static uint32_t sunl[NUM_RACES];

void fx_refresh(void) BANKED
{
    uint8_t r, c, b;
    for (r = 0; r < NUM_RACES; r++) {
        uint16_t u = (uint16_t)(1u << MOD_SHIPYARD);
        uint32_t su = (1UL << SM_MASS) | (1UL << SM_STEEL) | (1UL << SM_REACTOR) | (1UL << SM_AMMO) | (1UL << SM_CAP);
        memset(fxc[r], 0, NUM_FX);
        for (c = 0; c < NUM_CATS; c++) {
            for (b = 0; b < TIERS * 2; b++) {
                const Tech *t;
                uint16_t sum;
                if (!((g.races[r].own[c] >> b) & 1)) continue;
                t = &techs[c * 16 + b];
                if (t->smod) su |= (1UL << t->smod);
                if (t->fx == FX_SMOD) continue;
                if (t->fx == FX_UNLOCK) { u |= (uint16_t)(1u << t->val); continue; }
                sum = (uint16_t)(fxc[r][t->fx] + t->val);
                fxc[r][t->fx] = (sum > 250) ? 250 : (uint8_t)sum;
            }
        }
        unl[r] = u;
        sunl[r] = su;
    }
    ai_designs_refresh();
}

uint8_t tfx(uint8_t race, uint8_t fx) BANKED { return fxc[race][fx]; }
uint16_t mods_unlocked(uint8_t race) BANKED { return unl[race]; }
uint32_t smods_unlocked(uint8_t race) BANKED { return sunl[race]; }

/* ---- Ownership and research ------------------------------------------------------------ */

uint8_t tech_idx(uint8_t cat, uint8_t tier, uint8_t opt) BANKED
{
    return (uint8_t)(cat * 16 + tier * 2 + opt);
}

uint8_t tech_has(uint8_t race, uint8_t idx) BANKED
{
    return (uint8_t)((g.races[race].own[idx >> 4] >> (idx & 15)) & 1);
}

uint16_t tech_tier_cost(uint8_t tier) BANKED
{
    return (uint16_t)(500 + 350 * tier);
}

uint8_t tech_grant(uint8_t race, uint8_t idx) BANKED
{
    RaceState *rs = &g.races[race];
    uint8_t cat = (uint8_t)(idx >> 4), tier = (uint8_t)((idx >> 1) & 7);
    if (tier > rs->tier[cat] || tech_has(race, idx)) return 0;
    rs->own[cat] |= (uint16_t)(1u << (idx & 15));
    if (tier == rs->tier[cat]) rs->tier[cat]++;
    fx_refresh();
    return 1;
}

void tech_name(uint8_t idx, char *out) BANKED
{
    strcpy(out, techs[idx].name);
}

void tech_fx_text(uint8_t idx, char *out) BANKED
{
    const Tech *t = &techs[idx];
    char *e = out;
    if (t->fx == FX_UNLOCK) {
        strcpy(out, "NEW ");
        strcat(out, mods[t->val].name);
        return;
    }
    if (t->fx == FX_SMOD) {
        strcpy(out, "NEW ");
        smod_name(t->smod, out + 4);
        return;
    }
    *e++ = (fx_kind[t->fx] & 2) ? '-' : '+';
    e = fmt_u(e, t->val);
    if (fx_kind[t->fx] & 1) *e++ = '%';
    *e++ = ' ';
    strcpy(e, fx_label[t->fx]);
}

void tech_set_target(uint8_t race, uint8_t cat, uint8_t opt) BANKED
{
    RaceState *rs = &g.races[race];
    if (rs->tier[cat] >= TIERS) return;
    rs->rcat = cat;
    rs->ropt = opt;
}

uint8_t tech_research(uint8_t race) BANKED
{
    RaceState *rs = &g.races[race];
    uint16_t cost, add = rp_income(race);
    uint8_t idx;

    if (rs->rcat == 0xFF) {                       /* nothing chosen: points wait in the bank */
        rs->rp = (uint16_t)(rs->rp + add);
        if (rs->rp > 6000) rs->rp = 6000;
        return 0xFF;
    }
    rs->rp = (uint16_t)(rs->rp + add);
    if (rs->tier[rs->rcat] >= TIERS) { rs->rcat = 0xFF; return 0xFF; }
    cost = tech_tier_cost(rs->tier[rs->rcat]);
    if (rs->rp < cost) return 0xFF;
    rs->rp = (uint16_t)(rs->rp - cost);
    idx = tech_idx(rs->rcat, rs->tier[rs->rcat], rs->ropt);
    tech_grant(race, idx);
    rs->rcat = 0xFF;
    return idx;
}

uint8_t tech_count(uint8_t race) BANKED
{
    uint8_t c, b, n = 0;
    for (c = 0; c < NUM_CATS; c++)
        for (b = 0; b < 16; b++) n = (uint8_t)(n + ((g.races[race].own[c] >> b) & 1));
    return n;
}

/* A tech `from` owns that `race` lacks and is allowed to acquire (its tier is done or current). */
uint8_t tech_obtainable(uint8_t race, uint8_t from) BANKED
{
    uint8_t c, t, o, idx;
    for (c = 0; c < NUM_CATS; c++) {
        for (t = 0; t < TIERS && t <= g.races[race].tier[c]; t++) {
            for (o = 0; o < 2; o++) {
                idx = tech_idx(c, t, o);
                if (tech_has(from, idx) && !tech_has(race, idx)) return idx;
            }
        }
    }
    return 0xFF;
}

/* Trade with an empire: they hand over a tech, we hand over one of ours (or pay if we have none to give). */
uint8_t tech_trade(uint8_t race) BANKED
{
    RaceState *rs = &g.races[race], *me = &g.races[g.player];
    uint8_t want, give;
    uint16_t price;
    char nm[20];

    if (rs->rel == REL_WAR) return TR_WAR;
    if (rs->attitude < 40) return TR_REFUSED;
    want = tech_obtainable(g.player, race);
    if (want == 0xFF) return TR_NOTHING;
    give = tech_obtainable(race, g.player);
    if (give == 0xFF) {
        price = (uint16_t)(40 + 15 * ((want >> 1) & 7));
        if (me->credits < price) return TR_BROKE;
        me->credits = (uint16_t)(me->credits - price);
        rs->credits = (uint16_t)(rs->credits + price);
    } else {
        tech_grant(race, give);
    }
    tech_grant(g.player, want);
    att_add(race, 3);
    tech_name(want, nm);
    strcpy(ev_text, "GOT ");
    strncat(ev_text, nm, 16);
    return TR_OK;
}


/* ---- Trade negotiation --------------------------------------------------------------------------
 * A technology is worth 40 + 30 per tier in credits. A race asks for more than a technology is worth
 * when it dislikes you and less when it likes you: it wants (160 - attitude)% of the value. What you offer
 * counts only if they can use it (techs they lack, at a tier they can reach). Offering under half of what
 * they ask is an insult and costs favour. */

uint16_t tech_value(uint8_t idx) BANKED
{
    return (uint16_t)(40 + 30 * ((idx >> 1) & 7));
}

uint8_t tech_can_get(uint8_t race, uint8_t idx) BANKED
{
    return (uint8_t)(!tech_has(race, idx) && (uint8_t)((idx >> 1) & 7) <= g.races[race].tier[idx >> 4]);
}

uint8_t trade_wants(uint8_t race, uint8_t *out) BANKED
{
    uint8_t i, n = 0;
    for (i = 0; i < NUM_TECH; i++)
        if (tech_has(race, i) && tech_can_get(g.player, i)) out[n++] = i;
    return n;
}

uint8_t trade_gives(uint8_t race, uint8_t *out) BANKED
{
    uint8_t i, n = 0;
    for (i = 0; i < NUM_TECH; i++)
        if (tech_has(g.player, i) && tech_can_get(race, i)) out[n++] = i;
    return n;
}

uint16_t trade_need(uint8_t race, uint8_t want) BANKED
{
    uint8_t a = g.races[race].attitude;
    uint16_t pct = (uint16_t)(160 - a);
    return (uint16_t)((uint32_t)tech_value(want) * pct / 100);
}

uint8_t trade_deal(uint8_t race, uint8_t want, const uint8_t *offer, uint8_t n, uint16_t credits) BANKED
{
    RaceState *rs = &g.races[race], *me = &g.races[g.player];
    uint16_t val = credits, need;
    uint8_t i;
    if (rs->rel == REL_WAR) return TD_WAR;
    if (rs->attitude < 20) return TD_NOTALK;
    if (credits > me->credits) return TD_BROKE;
    for (i = 0; i < n; i++) if (tech_can_get(race, offer[i])) val = (uint16_t)(val + tech_value(offer[i]));
    if (!val) return TD_NOTHING;
    need = trade_need(race, want);
    if (val < need) {
        if ((uint16_t)(val * 2) < need) { att_add(race, -5); return TD_INSULT; }
        return TD_LOW;
    }
    me->credits = (uint16_t)(me->credits - credits);
    rs->credits = (uint16_t)(rs->credits + credits);
    for (i = 0; i < n; i++) tech_grant(race, offer[i]);
    tech_grant(g.player, want);
    att_add(race, 3);
    return TD_OK;
}

/* An AI reaches out: it wants one of your technologies and offers one of its own, or credits.
 * Fills g.enc_a (what they want), g.enc_b (their tech, 0xFF = none) and g.enc_c (credits). */
uint8_t trade_ai_offer(uint8_t race) BANKED
{
    RaceState *rs = &g.races[race];
    uint8_t mine[NUM_TECH], theirs[NUM_TECH], nm, nt, i, a, best = 0xFF;
    uint16_t va, d, bd = 9999, amt;
    nm = trade_gives(race, mine);
    if (!nm) return 0;
    a = mine[(uint8_t)((g.turn * 7 + race * 5) % nm)];
    va = tech_value(a);
    nt = trade_wants(race, theirs);
    for (i = 0; i < nt; i++) {
        uint16_t vb = tech_value(theirs[i]);
        d = (vb > va) ? (uint16_t)(vb - va) : (uint16_t)(va - vb);
        if (d < bd) { bd = d; best = theirs[i]; }
    }
    g.enc_a = a;
    g.enc_b = 0xFF;
    g.enc_c = 0;
    if (best != 0xFF && (uint32_t)tech_value(best) * 100 >= (uint32_t)va * 60) { g.enc_b = best; return 1; }
    amt = (uint16_t)((uint32_t)va * (55 + rs->attitude / 5) / 100);
    if (rs->credits < amt || !amt) return 0;
    g.enc_c = amt;
    return 1;
}

/* Hostile worlds need Planetology before anyone can settle them (v1.5):
 * barren = SOIL ENRICHMENT, ice = BIODOMES, lava = ATMOS GENERATOR. Home worlds and the other types are free. */
static const uint8_t colony_need[NUM_PTYPES] = {
    0xFF, 0xFF, 0xFF,
    CAT_PLANET * 16 + 1 * 2,        /* ice:    BIODOMES */
    CAT_PLANET * 16 + 0 * 2,        /* barren: SOIL ENRICHMENT */
    CAT_PLANET * 16 + 3 * 2         /* lava:   ATMOS GENERATOR */
};

uint8_t colony_need_tech(uint8_t race, uint8_t ptype) BANKED
{
    uint8_t n = colony_need[ptype];
    return (n != 0xFF && !tech_has(race, n)) ? n : 0xFF;     /* the missing tech, or 0xFF = free to settle */
}

