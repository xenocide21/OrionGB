#ifndef GAME_H
#define GAME_H

#include <gb/gb.h>
#include <stdint.h>

/* ---- Sizes ------------------------------------------------------------ */
#ifdef GBC_BUILD
#define VERSION_TXT "NON-COMM V1.5.0C"     /* Game Boy Color edition */
#else
#define VERSION_TXT "NON-COMM V1.5.0"
#endif

#define MAX_SYSTEMS 48
#define LAT_SYSTEMS 24   /* the hand-made lattice galaxy */
#define NUM_SYSTEMS (g.nsys)     /* systems in THIS galaxy: 16 / 24 / 32 / 48 */
#define WORLD_W     (world_w)    /* galaxy size in map tiles (set by map_build); the screen shows 10x14 of it */
#define WORLD_H     (world_h)
#define NUM_RACES   6
#define MAX_FLEETS  64      /* fleet slots shared by every empire (v1.5: was 48, v1.4.3: was 32; each slot costs 18 bytes of RAM) */
#define OLD_FLEETS  32      /* the slot count of saves made before 1.4.3 (game_widen converts them) */
#define MID_FLEETS  48      /* ... and of saves made by 1.4.3 to 1.4.9 */
#define MAX_SHIP_SPR 32     /* in-flight ship markers on the maps are sprites 1..32 */
#define BASE_HP     12     /* defense base: stationary gun */
#define BASE_ATK    5
#define NUM_SHIPS   10     /* design slots per empire (Fleet.n[] is indexed by design) */
#define AI_DES      6      /* design slots the AI uses */
#define MAX_SLOTS   8      /* module slots on the biggest hull */
#define NUM_CATS    4      /* technology categories */
#define TIERS       8      /* tiers per category; each tier offers two techs, you research one */
#define NUM_TECH    (NUM_CATS * TIERS * 2)
#define NUM_SL      5      /* production ratio bars */
#define NUM_MODS    14
#define MAX_BASES   9

#define NO_OWNER 0xFF
#define NO_SYS   0xFF
#define NO_DEST  0xFF

/* ---- Enums ------------------------------------------------------------ */
enum { RACE_TERRAN, RACE_COGWRIGHT, RACE_SSKAR, RACE_URSARI, RACE_PANTHARI, RACE_CORVARI };
enum { REL_WAR, REL_NEUTRAL, REL_PEACE, REL_ALLIED };
enum { CLS_NEUTRAL, CLS_YOURS, CLS_FRIEND, CLS_ENEMY };   /* how a system is drawn */

/* Design slots 0..5 hold the standard designs every empire starts with (the player may redesign them):
 * fighter, destroyer, cruiser, scout, colonizer, transport. Slots 6..9 are free for the player. */
enum { SH_FIGHTER, SH_DESTROYER, SH_CRUISER, SH_SCOUT, SH_COLONIZER, SH_TRANSPORT };

/* Hulls: what a design is built on. The first three fight. */
enum { HULL_FIGHTER, HULL_DESTROYER, HULL_CRUISER, HULL_SCOUT, HULL_COLONIZER, HULL_TRANSPORT, NUM_HULLS };
#define HULL_NONE 0xFF

/* Ship modules (ids; 0 = empty slot) and their kinds */
enum {
    SM_NONE, SM_MASS, SM_MISSILE, SM_ANTIMAT, SM_PULSE, SM_PHASOR, SM_PLASMA,
    SM_STEEL, SM_COMPOSITE, SM_TITANIUM, SM_REACTIVE, SM_ADAMANT, SM_NEUTRON,
    SM_DEFLECT, SM_ADVSHD, SM_INERTIAL, SM_ION, SM_FUSIONDRV, SM_WARP, SM_HYPER,
    SM_REACTOR, SM_FUSIONRC, SM_ZEROPT, SM_AMMO, SM_CAP, SM_TARGET, SM_ECM, SM_NEURAL, SM_REPAIR, NUM_SMODS
};
enum { K_NONE, K_BAL, K_EN, K_ARM, K_SHD, K_ENG, K_PWR, K_AMMO, K_CAP, K_CTL };

typedef struct {
    uint8_t hull;
    uint8_t mod[MAX_SLOTS];
    char    name[10];
} Design;

/* Derived statistics of a design (ships.c). Damage figures are per ship per round. */
typedef struct {
    uint8_t  hull, speed, resB, resE, regen, rech, nb, ne, z;
    uint16_t hp, cost, bdmg, edmg, ecost, ammo, cap, power;
    /* support ships (hulls without weapons) lend their accessories to the whole fleet in battle */
    uint8_t  aura_dmg, aura_ev, aura_regen, aura_rech;
    uint16_t aura_ammo, aura_chg;
} DStat;

/* Production ratio bars (percent of the planet's production each). */
enum { SL_SHIP, SL_DEF, SL_IND, SL_ECO, SL_TECH };

/* Planet modules (buildings). All but the shipyard are unlocked by technology. */
enum {
    MOD_SHIPYARD, MOD_BIODOME, MOD_HYDRO, MOD_ATMOS, MOD_SOIL, MOD_BANK, MOD_STOCK,
    MOD_DIPLO, MOD_ROBO, MOD_RECYCLE, MOD_SCANNER, MOD_LAB, MOD_SHIELD, MOD_CLONE
};
#define NO_MOD 0xFF

/* Planet flags (set by end-of-turn processing, read by the screens). */
#define PF_STARVE 1     /* population is dying of hunger */
#define PF_IMPORT 2     /* receiving food shipments */
#define PF_WASTE  4     /* pollution is not fully cleaned */
#define PF_ECOFED 8     /* food is being grown by the ECO bar */

/* Diplomatic encounters */
enum { ENC_NONE, ENC_HELLO, ENC_DEMAND, ENC_TECH, ENC_PEACE, ENC_WAR, ENC_TRADE, ENC_SURRENDER, ENC_HPEACE, ENC_HTRADE, ENC_HNOTE };   /* ENC_H*: from the other human player */
enum { OUT_NONE, OUT_BYE, OUT_PEACE, OUT_NOPEACE, OUT_PAID, OUT_BROKE, OUT_REFUSED, OUT_WAR, OUT_TECH, OUT_DECLINED, OUT_TRADED, OUT_SURRENDER, OUT_SENT };

/* New-game choices */
enum { MAP_LATTICE, MAP_SPIRAL, MAP_RANDOM, NUM_MAPS };
enum { SZ_SMALL, SZ_MEDIUM, SZ_LARGE, SZ_HUGE, SZ_TINY, NUM_SIZES };   /* 16 / 24 / 32 / 48 / 12 systems (TINY is last so old saves keep their size number) */
enum { RICH_LOW, RICH_NORMAL, RICH_HIGH };
enum { WIN_CONQUEST, WIN_DIPLOMACY, WIN_EITHER };
/* How the game ended (Game.outcome) */
enum { OC_NONE, OC_CONQUEST, OC_COUNCIL_WIN, OC_LOST, OC_COUNCIL_LOSS };
#define COUNCIL_EVERY 20
#define BOMBARD_TECHS 8       /* Starships techs needed for cruiser bombardment */
#define SUPPLY_PER_PLANET 7000   /* fleet value (tenths of PP) each planet supports for free */   /* turns between Supreme Leader votes */

/* Technology categories */
enum { CAT_CONSTRUCT, CAT_PLANET, CAT_SHIPS, CAT_COMPUTER };

/* Technology effects (tech.c). A tech has one effect and a value. */
enum {
    FX_NONE, FX_FACT_OUT, FX_FACT_COST, FX_SHIP_COST, FX_BASE_COST, FX_WASTE, FX_OPS,
    FX_ARMOR, FX_DEF, FX_ATK, FX_SPEED, FX_GROWTH, FX_FOOD, FX_TERRA, FX_PROD, FX_RP,
    FX_CREDITS, FX_SCAN, FX_DIPLO, FX_MAXPOP, FX_UNLOCK, FX_SMOD, NUM_FX
};

/* Planet types (illustration + flavor) */
enum { PT_TERRAN, PT_OCEAN, PT_DESERT, PT_ICE, PT_BARREN, PT_LAVA, NUM_PTYPES };

/* Screen ids (see main.c) */
enum {
    SCR_TITLE, SCR_RACE, SCR_GALAXY, SCR_PLANET, SCR_BUILD,
    SCR_FLEET, SCR_DIPLO, SCR_TECH, SCR_OPTIONS, SCR_ORDER, SCR_COLONIES, SCR_ENCOUNTER, SCR_END, SCR_MODS, SCR_MAP, SCR_SETUP, SCR_COUNCIL, SCR_TRADE, SCR_BATTLE, SCR_INTRO, SCR_ENDING, SCR_DESIGN, SCR_STARMAP, SCR_LINK, SCR_COUNT
};
#define SCR_STAY 0xFF   /* returned by update(): remain on this screen */

/* ---- Game data (everything in here is written to the save) ------------- */
typedef struct {
    uint8_t  owner;        /* race id, or NO_OWNER */
    uint8_t  bases;        /* defense bases */
    uint8_t  type;         /* PT_* (terraforming changes it) */
    uint8_t  mineral;      /* 0 poor, 1 normal, 2 rich, 3 ultra rich: factory output multiplier */
    uint16_t pop;          /* population in tenths (52 = 5.2) */
    uint16_t max_pop;      /* base capacity (terraforming adds to it) */
    uint8_t  pop_acc;      /* fractional population growth */
    uint8_t  fact;         /* factories */
    uint8_t  waste;        /* uncleaned industrial waste */
    uint8_t  terra;        /* bits 0-1: size stage, bits 2-3: soil stage */
    uint8_t  sl[NUM_SL];   /* ratio bars, percent, sum 100 (SL_*) */
    uint8_t  lock;         /* bitmask of locked ratio bars */
    uint8_t  ship;         /* SH_* type this planet builds */
    uint8_t  reloc;        /* new ships fly to this system (NO_DEST = stay) */
    uint8_t  flags;        /* PF_* */
    uint8_t  mod_build;    /* module under construction or NO_MOD */
    uint8_t  rethink;      /* AI: choose new production settings next turn */
    uint16_t sprog;        /* ship progress, tenths of PP */
    uint16_t dprog;        /* base progress */
    uint16_t iprog;        /* factory progress */
    uint16_t eprog;        /* terraforming progress */
    uint16_t reserve;      /* overflow production, spent on modules and ships */
    uint16_t mods;         /* bitmask of built modules (1 << MOD_*) */
    uint16_t mprog;        /* module progress */
} Planet;

typedef struct {
    uint8_t owner;         /* race id, or NO_OWNER = unused slot */
    uint8_t loc;           /* current system (origin while travelling) */
    uint8_t dest;          /* destination system or NO_DEST */
    uint8_t eta;           /* turns left while travelling */
    uint8_t n[NUM_SHIPS];  /* ships of each design */
    uint8_t ammo;          /* percent of ballistic ammunition left (refilled at a friendly shipyard) */
    uint8_t cargo;         /* population carried by transports, tenths */
    uint16_t wound;        /* hit points of damage the fleet has taken (repaired at a shipyard) */
} Fleet;

typedef struct {
    uint8_t  rel;          /* REL_* toward the player */
    uint8_t  attitude;     /* 0..100, how much the AI likes the player */
    uint8_t  tier[NUM_CATS];   /* tiers completed per category */
    uint16_t own[NUM_CATS];    /* owned techs: bit (tier*2 + option) */
    uint8_t  rcat;         /* category being researched, or 0xFF */
    uint8_t  ropt;         /* which of the two options */
    uint16_t rp;           /* research points banked toward the current tier, tenths */
    uint16_t credits;
    uint8_t  broke;        /* 1 = could not pay upkeep last turn (modules are offline) */
    uint8_t  explored[6];  /* bitmask of systems this race has seen */
    uint8_t  enc_cd;       /* turns until this race may contact the player again */
} RaceState;

typedef struct {
    uint16_t ships_killed, ships_lost;     /* enemy / own ships destroyed in battle */
    uint16_t troops_killed, troops_lost;   /* enemy / own troops lost in invasions (whole population units) */
    uint8_t  planets_taken, planets_lost;  /* planets the player captured / lost to invasion */
} Stats;

typedef struct {
    uint16_t  turn;
    uint8_t   player;      /* race id of the human player */
    uint8_t   sel;         /* selected system on the galaxy map */
    uint8_t   met;         /* bitmask of races that have made contact with the player */
    uint8_t   inplay;      /* bitmask of the races in this game */
    uint8_t   enc_race;    /* pending diplomatic encounter (shown after end turn) */
    uint8_t   enc_kind;    /* ENC_* */
    uint8_t   enc_a;       /* ENC_TRADE: tech they want from you */
    uint8_t   enc_b;       /* ENC_TRADE: tech they offer, or 0xFF */
    uint16_t  enc_c;       /* ENC_TRADE: credits they offer */
    uint8_t   map, opps, rich, win;   /* new-game choices */
    uint16_t  seed;        /* map generator seed */
    uint8_t   outcome;     /* OC_* once the game is over */
    uint8_t   council;     /* 1 = a Supreme Leader vote is due */
    uint8_t   nsys;        /* systems in this galaxy */
    uint8_t   size;        /* SZ_* */
    Planet    planets[MAX_SYSTEMS];
    Fleet     fleets[MAX_FLEETS];
    RaceState races[NUM_RACES];
    uint8_t   arel[NUM_RACES][NUM_RACES];   /* AI-to-AI relation (REL_*), 0xFF = never met */
    uint8_t   aatt[NUM_RACES][NUM_RACES];   /* AI-to-AI attitude 0..100 */
    Stats     stats;       /* war record, shown when the game ends */
    Design    pdes[NUM_SHIPS];   /* the player's ship designs */
} Game;

typedef struct {
    uint8_t sfx;
    uint8_t music;
    uint8_t difficulty;    /* 0 easy, 1 normal, 2 hard */
    uint8_t autosave;
} Options;

/* Pending fleet order (not saved): set by the fleet screen, completed on the galaxy map. */
typedef struct {
    uint8_t active;
    uint8_t reloc;         /* 1 = choosing a relocation target for planet `fleet` */
    uint8_t fleet;
    uint8_t cnt[NUM_SHIPS];
} Order;

/* Record of this turn's fights, replayed as battle scenes (not saved). Snapshot 0 = before, 1..rounds = after each round. */
#define MAX_BATTLES 6
typedef struct { uint8_t n[4]; uint8_t bases; uint8_t hp; } BSnap;     /* ships by hull (fighter, destroyer, cruiser, other); hp = % of the side's full starting health */
typedef struct {
    uint8_t sys, foe, owner;      /* system, the AI empire fought, planet owner (NO_OWNER = open space) */
    uint8_t rounds, result;       /* result: 0 standoff, 1 you won, 2 you lost */
    uint8_t pts, ptd, hts, htd;   /* attack / defense tech bonus percent, you and them */
    BSnap p[4], h[4];
} Battle;
extern Battle battles[MAX_BATTLES];
extern uint8_t n_battles;
extern uint8_t mp_buf[];                 /* link scratch: one order record; on the host between turns [0] = fights kept for the guest, then Battle records */
#define MP_NBAT ((sizeof(Design) * NUM_SHIPS - 1) / sizeof(Battle))
uint8_t mp_council(uint8_t vote) BANKED;
uint16_t save_checksum(const uint8_t *p, uint16_t n) BANKED;
void game_widen(uint8_t from) BANKED;                    /* save.c: turn an old-layout Game (32 fleet slots) sitting in g into the current layout */              /* save.c */
void mp_save(void) BANKED;               /* host: the link extras to go with save_game() */
extern uint8_t mp_lost;                  /* 1 = a link game dropped: no autosave until a new game or a resume */ /* link: both humans vote; returns the winning race or 0xFF */
extern uint8_t battle_pos;      /* which battle the scene is showing */
uint8_t turn_followup(void) BANKED;      /* what to show after a turn: end screen, council, encounter or SCR_STAY */

extern Game g;
extern Options opt;
extern Order ord;
extern uint8_t back_to;       /* screen the planet view returns to (SCR_GALAXY by default) */
extern char ev_text[24];     /* last notable event from end-of-turn processing ("" = none) */

/* ---- Constant tables (data.c, always in ROM bank 0) ---------------------- */
extern uint8_t sys_x[MAX_SYSTEMS];                    /* filled by map_build() */
extern uint8_t sys_y[MAX_SYSTEMS];
extern const char *sys_name[MAX_SYSTEMS];
extern const char *const sys_name_base[MAX_SYSTEMS];
extern uint8_t world_w, world_h;
extern const uint8_t size_systems[NUM_SIZES];

typedef struct { uint8_t race, map, opps, rich, win; uint16_t seed; uint8_t size; } NewGame;   /* seed 0 = pick one */
extern NewGame ng;                                    /* choices made on the new-game screens (not saved) */
extern const uint8_t sys_ptype[LAT_SYSTEMS];
extern const uint8_t sys_maxpop[LAT_SYSTEMS];

typedef struct {
    const char *name;
    const char *desc1;
    const char *desc2;
    uint8_t growth;        /* % pop growth rate */
    uint8_t prod_mult;     /* production per pop, x10 */
} RaceInfo;
extern const RaceInfo race_info[NUM_RACES];
extern const char *const rel_name[4];
extern const uint8_t ai_base[NUM_RACES];     /* baseline attitude: the race's temperament */



extern const char *const sl_name[NUM_SL];
extern const char *const cat_name[NUM_CATS];
extern const char *const mineral_name[4];
extern const uint8_t sys_mineral[LAT_SYSTEMS];
extern const char *const ptype_name[NUM_PTYPES];

/* ---- Game logic (game.c, banked) ----------------------------------------- */
void     game_new(uint8_t player_race) BANKED;       /* uses ng for map and options */
void     map_build(void) BANKED;                     /* sys_x/sys_y/sys_name from g.map and g.seed */
void     map_fill_planets(void) BANKED;              /* planet types, sizes and minerals for the map */
uint8_t  map_home(uint8_t k) BANKED;                 /* home system of empire k (0 = the player's) */
uint8_t  council_ai_vote(uint8_t race) BANKED;       /* who an AI votes for (a race id) */
uint8_t  council_winner(uint8_t player_vote) BANKED; /* race that got every vote, or 0xFF */
void     game_end_turn(void) BANKED;
void     demo_begin(void) BANKED;                    /* attract mode: load the demo position */
uint8_t  demo_keys(uint8_t *done) BANKED;             /* attract mode: scripted keys for this frame */
extern uint8_t demo_on;
void play_reset(void) BANKED;                  /* play time: see playtime.c */
void play_tick(uint8_t screen) BANKED;
void play_get(uint16_t *hours, uint8_t *minutes) BANKED;
void play_save(void) BANKED;
void play_load(void) BANKED;
uint8_t contempt_get(void) BANKED;              /* civ.c: how useless the galaxy thinks you are, 0..100 */
void contempt_set(uint8_t c) BANKED;
uint16_t civ_rating(uint8_t race) BANKED;
/* link.c: link cable (v1.4) */
enum { LINK_NONE, LINK_HOST, LINK_GUEST };
extern uint8_t link_role, link_fast;
extern uint16_t link_blocks, link_errors;
extern uint8_t mp_on, mp_peer, mp_pending;   /* two-human game: on / the other human's race (0xFF none) / host picked LINK PLAY */
typedef struct {                       /* what the AI races think of the guest (the host's own lives in Game) */
    uint8_t rel[NUM_RACES], att[NUM_RACES], cd[NUM_RACES];
    uint8_t met, enc_race, enc_kind, enc_a, enc_b;
    uint16_t enc_c;
    Stats stats;
} Persp;
extern Persp gp;
void persp_swap(void) BANKED;                /* exchange Game's per-human diplomacy fields with gp */
void diplo_drift(void) BANKED;               /* per-human attitude drift (econ.c) */
/* Offers between the two humans: proposed in one turn, answered in the next, settled by the host. */
enum { HO_NONE, HO_PEACE, HO_TRADE, HO_WAR };
enum { HN_NONE, HN_PEACE, HN_NOPEACE, HN_TRADE, HN_NOTRADE, HN_FAILED, HN_WAR };   /* what the proposer is told */
typedef struct { uint8_t kind, ask, give[4]; uint16_t cr; } HOffer;   /* trade: I give techs + credits for your tech `ask` */
extern HOffer ho_out, ho_in;                 /* my proposal this turn / the proposal I am answering */
extern uint8_t ho_reply;                     /* my answer: 0 none, 1 accept, 2 decline */
#define human_peer(r) (mp_on && (r) == mp_peer)
extern Design mp_des[NUM_SHIPS];             /* the other human's ship designs (host side: the guest's) */
extern uint8_t link_patience;                /* failed blocks tolerated before link_swap gives up (0 = never) */
#define is_human(r) ((r) == g.player || (mp_on && (r) == mp_peer))
void mp_turn(void) BANKED;                   /* end of turn in a link game: swap orders, host runs the turn, host deals the result */
extern uint8_t mp_taken, mp_second;                     /* races already picked, as a bitmask (race screen greys them out) */
uint8_t mp_begin(uint8_t role) BANKED;       /* connect, roll for first pick; returns the next screen */
uint8_t mp_pick_done(uint8_t race) BANKED;   /* race screen: a race was chosen; returns the next screen */
uint8_t mp_guest_wait(void) BANKED;
uint8_t mp_host_start(void) BANKED;          /* host: wait for a guest, deal the galaxy; 1 = game started */
uint8_t link_connect(uint8_t role) BANKED;
uint8_t link_swap(const uint8_t *out, uint16_t outlen, uint8_t *in, uint16_t inmax, uint16_t *inlen) BANKED;
void civ_review(void) BANKED;
void dpad_reset(void) BANKED;                  /* free-cursor input: see dpad.c */
uint8_t dpad_step(uint8_t keys) BANKED;
void     turn_tick(void) BANKED;                     /* one step of end-turn progress */
extern uint8_t prog_n, prog_total;
extern void (*progress_hook)(void);
void     turn_progress(void);                        /* draws the end-turn progress bar (gfx.c, bank 0) */
uint8_t  sys_class(uint8_t sys) BANKED;
void     repair_fleets(void) BANKED;      /* idle damaged fleets at an own shipyard planet are restored */
uint16_t fleet_maxhp(const Fleet *f) BANKED;
uint8_t  race_class(uint8_t owner) BANKED;
uint8_t  fleet_trip(uint8_t fi) BANKED;
uint8_t  ships_at(uint8_t sys) BANKED;          /* stationary ships of any owner */
uint8_t  systems_owned(uint8_t race) BANKED;
uint8_t  ships_owned(uint8_t race) BANKED;
uint16_t planet_prod(uint8_t sys) BANKED;       /* production per turn, tenths of PP */
uint16_t planet_growth(uint8_t sys) BANKED;     /* pop growth per turn, hundredths of a tenth */
uint16_t pop_cap(uint8_t sys) BANKED;           /* effective max population, tenths */
uint8_t  fact_max(uint8_t sys) BANKED;          /* factories the planet can ever operate */
uint8_t  fact_oper(uint8_t sys) BANKED;         /* factories operated right now */
uint16_t waste_gen(uint8_t sys) BANKED;
void     planet_alloc(uint8_t sys, uint8_t *pct5) BANKED;   /* effective ratio bars (eco forced up to cleaning) */
uint8_t  slider_set(uint8_t sys, uint8_t row, uint8_t pct) BANKED;
uint8_t  planet_food(uint8_t sys, int16_t *delta) BANKED;   /* 0 clean, 1 eco-fed, 2 import, 3 starving */
uint16_t fact_cost(uint8_t race) BANKED;
uint16_t base_cost(uint8_t race) BANKED;
uint8_t  mod_on(uint8_t sys, uint8_t m) BANKED;
uint8_t  mod_can_build(uint8_t sys, uint8_t m) BANKED;
void     mod_start(uint8_t sys, uint8_t m) BANKED;
uint8_t  planet_habit(uint8_t sys) BANKED;                   /* natural food %: 120 lush .. 30 hostile */
uint8_t  terra_task(uint8_t sys, uint16_t *cost) BANKED;    /* 0 none, 1 size, 2 atmosphere, 3 soil */
uint8_t  ship_eta(uint8_t sys) BANKED;                      /* turns to the next ship, 0 = n/a */
void     init_colony(uint8_t sys, uint8_t owner, uint16_t pop) BANKED;
int16_t  credits_income(uint8_t race) BANKED;   /* net per turn */
void     credits_parts(uint8_t race, uint16_t *tax, uint16_t *trade, uint16_t *upkeep) BANKED;
uint16_t rp_income(uint8_t race) BANKED;        /* research per turn, tenths */
uint16_t planet_rp(uint8_t sys) BANKED;

/* tech.c (banked): technology tree, effects, modules */
void     fx_refresh(void) BANKED;                        /* recompute cached effects (call after any tech change) */
uint8_t  tfx(uint8_t race, uint8_t fx) BANKED;           /* summed effect value */
uint16_t mods_unlocked(uint8_t race) BANKED;             /* bitmask of planet modules the race may build */
uint32_t smods_unlocked(uint8_t race) BANKED;            /* bitmask of ship modules the race may fit */
uint8_t  tech_has(uint8_t race, uint8_t idx) BANKED;
uint8_t  colony_need_tech(uint8_t race, uint8_t ptype) BANKED;   /* tech still missing before this planet type can be settled, 0xFF = none */
uint8_t  tech_idx(uint8_t cat, uint8_t tier, uint8_t opt) BANKED;
uint16_t tech_tier_cost(uint8_t tier) BANKED;            /* tenths of RP */
uint8_t  tech_grant(uint8_t race, uint8_t idx) BANKED;   /* 1 = newly acquired */
void     tech_name(uint8_t idx, char *out) BANKED;       /* out: at least 17 bytes */
void     tech_fx_text(uint8_t idx, char *out) BANKED;    /* out: at least 21 bytes */
void     tech_set_target(uint8_t race, uint8_t cat, uint8_t opt) BANKED;
uint8_t  tech_research(uint8_t race) BANKED;             /* bank this turn's RP; returns tech idx finished or 0xFF */
uint8_t  tech_obtainable(uint8_t race, uint8_t from) BANKED;   /* a tech `from` has that `race` can acquire, or 0xFF */
uint8_t  tech_trade(uint8_t race) BANKED;                /* player trades with `race`: TR_* */
uint8_t  tech_count(uint8_t race) BANKED;
enum { TR_OK, TR_NOTHING, TR_NOGIVE, TR_REFUSED, TR_BROKE, TR_WAR };
/* Trade negotiation (tech.c) */
enum { TD_OK, TD_NOTHING, TD_LOW, TD_INSULT, TD_BROKE, TD_WAR, TD_NOTALK };
uint16_t tech_value(uint8_t idx) BANKED;                         /* what a technology is worth, in credits */
uint8_t  tech_can_get(uint8_t race, uint8_t idx) BANKED;         /* race lacks it and has the tier for it */
uint8_t  trade_wants(uint8_t race, uint8_t *out) BANKED;         /* techs `race` has that you can get; returns count */
uint8_t  trade_gives(uint8_t race, uint8_t *out) BANKED;         /* your techs that `race` can use; returns count */
uint16_t trade_need(uint8_t race, uint8_t want) BANKED;          /* value they ask for `want` at their current mood */
uint8_t  trade_deal(uint8_t race, uint8_t want, const uint8_t *offer, uint8_t n, uint16_t credits) BANKED;   /* TD_* */
uint8_t  trade_ai_offer(uint8_t race) BANKED;                    /* fills g.enc_a/b/c: what they want and offer */
void     mod_info(uint8_t m, char *name, char *l1, char *l2, uint16_t *cost, uint8_t *upkeep) BANKED;
uint16_t mod_cost(uint8_t m) BANKED;
uint8_t  mod_upkeep(uint8_t m) BANKED;
uint8_t  at_war(uint8_t a, uint8_t b) BANKED;   /* are these two empires at war? */
uint8_t  fleet_total(const Fleet *f) BANKED;
uint8_t  sys_dist(uint8_t a, uint8_t b) BANKED;               /* travel distance in tiles */
void     explore_around(uint8_t race, uint8_t sys, uint8_t radius) BANKED;  /* mark systems within radius as seen */
uint8_t  can_invade(uint8_t fi) BANKED;
uint8_t  do_invade(uint8_t fi) BANKED;     /* 2 = captured, 1 = repelled */
void     att_add(uint8_t race, int8_t delta) BANKED;

/* ships.c (banked): hulls, ship modules, designs */
void     hull_name(uint8_t h, char *out) BANKED;
uint8_t  hull_slots(uint8_t h) BANKED;
uint8_t  hull_z(uint8_t h) BANKED;
uint8_t  hull_req(uint8_t h) BANKED;
uint8_t  hull_armed(uint8_t h) BANKED;
uint8_t  hull_unlocked(uint8_t race, uint8_t h) BANKED;
uint8_t  smod_kind(uint8_t m) BANKED;
void     smod_name(uint8_t m, char *out) BANKED;
uint16_t smod_cost(uint8_t m, uint8_t z) BANKED;
uint8_t  smod_a(uint8_t m) BANKED;
uint8_t  smod_b(uint8_t m) BANKED;
uint8_t  smod_fits(uint8_t hull, uint8_t slot, uint8_t m) BANKED;   /* module m in slot i of the hull */
char     hull_slot_type(uint8_t h, uint8_t i) BANKED;               /* 'W' 'E' 'P' 'D' or 'A' */
uint8_t  design_hull(uint8_t race, uint8_t d) BANKED;          /* HULL_NONE = empty slot */
void     design_get(uint8_t race, uint8_t d, Design *o) BANKED;
void     design_name(uint8_t race, uint8_t d, char *out) BANKED;   /* out: 9 bytes */
void     design_default(uint8_t d, Design *o) BANKED;
void     design_set_defaults(void) BANKED;
uint8_t  design_in_use(uint8_t race, uint8_t d) BANKED;
void     dstat(uint8_t race, uint8_t d, DStat *o) BANKED;
void     dstat_of(uint8_t race, const Design *d, DStat *o) BANKED;
uint16_t ship_cost(uint8_t race, uint8_t d) BANKED;            /* tenths of PP, after technology savings */
uint16_t ship_cost_of(uint8_t race, const Design *d) BANKED;
uint8_t  ship_unlocked(uint8_t race, uint8_t d) BANKED;
uint8_t  ship_speed(uint8_t race, uint8_t d) BANKED;
void     design_enter(void) BANKED;
uint8_t  design_update(uint8_t keys, uint8_t pressed) BANKED;
void     design_auto(uint8_t role, Design *o) BANKED;       /* best design of a role for the player's tech */
void     ai_designs_refresh(void) BANKED;                      /* rebuild every AI empire's designs from its technology */
uint8_t  fleet_hull_n(const Fleet *f, uint8_t hull) BANKED;    /* ships of a hull type in a fleet */
uint8_t  fleet_armed(const Fleet *f) BANKED;                   /* warships in a fleet */

/* ai.c (banked) */
void     ai_turn(void) BANKED;             /* all AI empires act */
uint8_t  ai_temper(uint8_t r) BANKED;      /* an AI's starting mood toward the player (nature plus old grudges) */
void     enc_update(void) BANKED;          /* contact + periodic encounters */
uint16_t enc_demand_amount(void) BANKED;
uint8_t  enc_tech_idx(uint8_t race) BANKED;                /* tech they could give us, or 0xFF */
uint8_t  enc_resolve(uint8_t choice) BANKED;               /* returns OUT_* */

uint8_t  fleet_eta(uint8_t fi, uint8_t dest, const uint8_t *cnt) BANKED;    /* turns, 0 = can't go */
uint8_t  fleet_send(uint8_t fi, uint8_t dest, const uint8_t *cnt) BANKED;   /* 1 = ordered */
uint8_t  can_colonize(uint8_t fi) BANKED;
uint8_t  do_colonize(uint8_t fi) BANKED;
uint8_t  pop_load(uint8_t fi) BANKED;      /* returns tenths of pop moved */
uint8_t  pop_unload(uint8_t fi) BANKED;
void     merge_idle(uint8_t sys, uint8_t owner) BANKED;
uint8_t  fleets_free(void) BANKED;                              /* unused fleet slots (shared by all empires) */
void     fleets_compact(uint8_t keep) BANKED;                           /* merge fleets that are in the same place doing the same thing */
uint8_t  fleet_slot_ok(uint8_t owner) BANKED;                   /* may this empire start another fleet? (the AIs leave a few slots free) */
void     add_ship(uint8_t owner, uint8_t sys, uint8_t type) BANKED;   /* one ship joins the idle fleet at sys */
void     move_fleets(void) BANKED;
void     resolve_battles(void) BANKED;
void     bombard_planets(void) BANKED;     /* cruisers (8 starship techs) knock out enemy bases */
uint8_t  can_bombard(uint8_t race) BANKED;

#define EXPLORED_BYTES 6
#define EXPLORED_BY(r, i) (g.races[r].explored[(i) >> 3] & (1 << ((i) & 7)))
#define EXPLORED(i) EXPLORED_BY(g.player, i)

/* ---- Save data (save.c) ------------------------------------------------- */
uint8_t save_exists(void) BANKED;
void    save_game(void) BANKED;
uint8_t load_game(void) BANKED;
void    erase_save(void) BANKED;
void    options_load(void) BANKED;
void    options_save(void) BANKED;

#endif
