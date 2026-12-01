#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"

/*
 * Save data lives in cartridge SRAM (MBC5 + RAM + battery, 8 KB):
 *   0xA000  game block    "OG12" + save_checksum(2) + Game struct
 *   0xBF00  options block "OPT1" + save_checksum(2) + Options struct
 * Bump the magic when the Game struct changes so old saves are ignored.
 */
#define GAME_BASE ((uint8_t *)0xA000)
#define OPT_BASE  ((uint8_t *)0xBF00)
#define MP_BASE   ((uint8_t *)0xB800)     /* link game extras (host only), tied to the game block by its checksum */

static const uint8_t GAME_MAGIC[4] = { 'O', 'G', '1', '2' };
static const uint8_t OPT_MAGIC[4]  = { 'O', 'P', 'T', '1' };

uint16_t save_checksum(const uint8_t *p, uint16_t n) BANKED
{
    uint16_t s = 0x1234;
    while (n--) {
        s = (uint16_t)((s << 1) | (s >> 15));
        s ^= *p++;
        s += 0x0101;
    }
    return s;
}

static uint8_t block_valid(const uint8_t *base, const uint8_t *magic, uint16_t len)
{
    uint8_t i;
    uint16_t stored;
    for (i = 0; i < 4; i++) {
        if (base[i] != magic[i]) return 0;
    }
    stored = (uint16_t)(base[4] | ((uint16_t)base[5] << 8));
    return save_checksum(base + 6, len) == stored;
}

static void block_write(uint8_t *base, const uint8_t *magic, const void *data, uint16_t len)
{
    uint8_t i;
    uint16_t c = save_checksum((const uint8_t *)data, len);
    for (i = 0; i < 4; i++) base[i] = magic[i];
    base[4] = (uint8_t)(c & 0xFF);
    base[5] = (uint8_t)(c >> 8);
    memcpy(base + 6, data, len);
}

/* Saves made before 1.4.3 hold 32 fleet slots; game_widen() (ships.c, banked: bank 0 is full) converts them. */
#define SIZE_FOR(n) ((uint16_t)(sizeof(Game) - (uint16_t)(MAX_FLEETS - (n)) * sizeof(Fleet)))

/* the fleet-slot counts a save may have been written with, newest first */
static const uint8_t slot_sets[3] = { MAX_FLEETS, MID_FLEETS, OLD_FLEETS };

static uint8_t which_save(void)         /* index into slot_sets, or 3 = no valid save */
{
    uint8_t i;
    for (i = 0; i < 3; i++) if (block_valid(GAME_BASE, GAME_MAGIC, SIZE_FOR(slot_sets[i]))) break;
    return i;
}

uint8_t save_exists(void) BANKED
{
    uint8_t ok;
    ENABLE_RAM;
    SWITCH_RAM(0);
    ok = which_save() < 3;
    DISABLE_RAM;
    return ok;
}

void save_game(void) BANKED
{
    if (demo_on) return;                  /* the attract-mode demo never overwrites a real save */
    ENABLE_RAM;
    SWITCH_RAM(0);
    block_write(GAME_BASE, GAME_MAGIC, &g, sizeof(Game));
    DISABLE_RAM;
    play_save();
}

uint8_t load_game(void) BANKED
{
    uint8_t i;
    ENABLE_RAM;
    SWITCH_RAM(0);
    i = which_save();
    if (i < 3) {
        memcpy(&g, GAME_BASE + 6, SIZE_FOR(slot_sets[i]));
        if (i) game_widen(slot_sets[i]);               /* a save from before the fleet slots grew */
    }
    DISABLE_RAM;
    if (i < 3) play_load();
    return i < 3;
}

void erase_save(void) BANKED
{
    ENABLE_RAM;
    SWITCH_RAM(0);
    GAME_BASE[0] = 0;
    GAME_BASE[1] = 0;
    MP_BASE[0] = 0;
    DISABLE_RAM;
}

void options_load(void) BANKED
{
    uint8_t ok;
    ENABLE_RAM;
    SWITCH_RAM(0);
    ok = block_valid(OPT_BASE, OPT_MAGIC, sizeof(Options));
    if (ok) memcpy(&opt, OPT_BASE + 6, sizeof(Options));
    DISABLE_RAM;
    if (!ok) {
        opt.sfx = 1;
        opt.music = 1;
        opt.difficulty = 1;
        opt.autosave = 1;
    }
}

void options_save(void) BANKED
{
    ENABLE_RAM;
    SWITCH_RAM(0);
    block_write(OPT_BASE, OPT_MAGIC, &opt, sizeof(Options));
    DISABLE_RAM;
}
