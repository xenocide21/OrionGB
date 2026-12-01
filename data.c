#include "game.h"

/* Non-banked data: lives in ROM bank 0 so every screen can read it. */
Game g;
Options opt;
Order ord;
uint8_t back_to = SCR_GALAXY;
char ev_text[24];

/* ---- Star systems ----------------------------------------------------------
 * Positions are tile coordinates inside the map area on the galaxy screen.
 * Names are real star names (9 characters max for the info panel).
 */
uint8_t sys_x[MAX_SYSTEMS];          /* positions come from the chosen map (map.c) */
uint8_t sys_y[MAX_SYSTEMS];
const char *sys_name[MAX_SYSTEMS];
uint8_t world_w = 20, world_h = 28;
const uint8_t size_systems[NUM_SIZES] = { 16, 24, 32, 48 };   /* points into sys_name_base, shuffled per map */
NewGame ng = { 0, MAP_LATTICE, 3, RICH_NORMAL, WIN_EITHER, 0, SZ_MEDIUM };

const char *const sys_name_base[MAX_SYSTEMS] = {
    "DENEB", "VEGA", "CAPELLA", "ALTAIR", "POLLUX", "REGULUS", "SPICA", "PROCYON",
    "CASTOR", "SIRIUS", "CANOPUS", "ANTARES", "MIZAR", "ARCTURUS", "TAU CETI", "RIGEL",
    "ALDEBARAN", "BELLATRIX", "FOMALHAUT", "ACHERNAR", "SOL", "ALCOR", "HADAR", "SHAULA",
    /* extra names for the larger galaxies */
    "ALGOL", "MIRACH", "ALPHARD", "DENEBOLA", "MIRFAK", "SADR", "ELNATH", "NUNKI",
    "SCHEAT", "ALIOTH", "DUBHE", "MERAK", "PHECDA", "ALKAID", "MIRA", "ALPHECCA",
    "ENIF", "ALGENIB", "HAMAL", "DIPHDA", "ALNILAM", "MINTAKA", "SABIK", "ALNITAK"
};

/* planet type and maximum population (tenths) per system */
const uint8_t sys_ptype[LAT_SYSTEMS] = {
    PT_DESERT, PT_BARREN, PT_TERRAN, PT_BARREN, PT_TERRAN, PT_OCEAN, PT_TERRAN, PT_DESERT,
    PT_DESERT, PT_TERRAN, PT_LAVA, PT_ICE, PT_ICE, PT_LAVA, PT_ICE, PT_BARREN,
    PT_DESERT, PT_ICE, PT_BARREN, PT_LAVA, PT_OCEAN, PT_BARREN, PT_OCEAN, PT_OCEAN
};
const uint8_t sys_maxpop[LAT_SYSTEMS] = {
    40, 80, 90, 120, 60, 110, 110, 110, 50, 110, 40, 60,
    70, 40, 70, 50, 80, 60, 120, 110, 120, 120, 70, 100
};

const char *const ptype_name[NUM_PTYPES] = {
    "TERRAN", "OCEAN", "DESERT", "ICE", "BARREN", "LAVA"
};

/* ---- Races ------------------------------------------------------------------ */
const RaceInfo race_info[NUM_RACES] = {
    { "TERRANS",   "BALANCED. BONUS TO", "TRADE & DIPLOMACY.", 6, 10 },
    { "COGWRIGHT", "HIGH PRODUCTION,",   "SLOW POP GROWTH.",    4, 14 },
    { "SSKAR",     "FAST BREEDERS, WEAK", "AT RESEARCH.",       9,  9 },
    { "URSARI",    "STRONG TROOPS AND",  "CHEAP DEFENSE.",      5, 10 },
    { "PANTHARI",  "BEST GUNNERS. THEY", "STRIKE FIRST.",       5, 11 },
    { "CORVARI",   "FAST, HARD TO HIT,", "WEAK FORCE FIELDS.",  6, 10 }
};

/* temperament: Terrans friendly, Cogwright coolly logical, Sskar aggressive, Ursari honorable,
 * Panthari proud hunters, Corvari restless and flighty */
const uint8_t ai_base[NUM_RACES] = { 50, 55, 30, 45, 40, 45 };

const char *const rel_name[4] = { "WAR", "NEUTRAL", "PEACE", "ALLIED" };

/* ---- Ships ------------------------------------------------------------------
 * Combat triangle: FIGHTER > CRUISER > DESTROYER > FIGHTER.
 * cost in tenths of PP, speed in tiles per turn.
 */
const ShipInfo ship_info[NUM_SHIPS] = {
    { "FIGHTER",   150, 3,  4, 5, 0, "BEATS CRUISERS.",    "CHEAP, FAST SWARM." },
    { "DESTROYER", 300, 5,  8, 4, 1, "BEATS FIGHTERS.",    "NEEDS STARSHIPS 1." },
    { "CRUISER",   600, 9, 16, 3, 3, "BEATS DESTROYERS.",  "NEEDS STARSHIPS 3." },
    { "SCOUT",      80, 0,  2, 7, 0, "FAST. REVEALS",      "NEARBY SYSTEMS." },
    { "COLONIZER", 500, 0,  6, 3, 0, "FOUNDS A COLONY ON", "A FREE SYSTEM." },
    { "TRANSPORT", 250, 0,  6, 3, 0, "MOVES 1.0 POP EACH", "TO OTHER PLANETS." }
};

/* ---- Production ratio bars, technology categories, mineral wealth --------------- */
const char *const sl_name[NUM_SL] = { "SHIP", "DEF", "IND", "ECO", "TECH" };
const char *const cat_name[NUM_CATS] = { "CONSTRUCTION", "PLANETOLOGY", "STARSHIPS", "COMPUTERS" };
const char *const mineral_name[4] = { "POOR", "NORMAL", "RICH", "ULTRA RICH" };

/* mineral wealth per system (factory output x0.5 / x1 / x1.5 / x2). Home worlds are all NORMAL. */
const uint8_t sys_mineral[LAT_SYSTEMS] = {
    1, 2, 1, 1, 0, 1, 2, 1, 0, 3, 3, 1,
    0, 2, 1, 0, 1, 2, 1, 3, 1, 2, 1, 1
};

Battle battles[MAX_BATTLES];
uint8_t n_battles;
uint8_t battle_pos;
