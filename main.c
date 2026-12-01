/*
 * Orion GB - v1.12.2
 * Unofficial, non-commercial fan project. Not affiliated with or endorsed by
 * the rights holders of Master of Orion.
 *
 * main.c: boot, input (with D-pad auto-repeat) and the screen state machine.
 * Each screen is an enter() that draws it and an update() that handles input
 * and returns the next screen id (or SCR_STAY).
 */

#include <gb/gb.h>
#include "game.h"
#include "gfx.h"
#include "music.h"

/* Screens live in switchable ROM banks, so they are called directly (BANKED)
 * rather than through a function-pointer table. */
void title_enter(void) BANKED;   uint8_t title_update(uint8_t keys, uint8_t pressed) BANKED;
void race_enter(void) BANKED;    uint8_t race_update(uint8_t keys, uint8_t pressed) BANKED;
void galaxy_enter(void) BANKED;  uint8_t galaxy_update(uint8_t keys, uint8_t pressed) BANKED;
void planet_enter(void) BANKED;  uint8_t planet_update(uint8_t keys, uint8_t pressed) BANKED;
void build_enter(void) BANKED;   uint8_t build_update(uint8_t keys, uint8_t pressed) BANKED;
void tech_enter(void) BANKED;    uint8_t tech_update(uint8_t keys, uint8_t pressed) BANKED;
void order_enter(void) BANKED;   uint8_t order_update(uint8_t keys, uint8_t pressed) BANKED;
void colonies_enter(void) BANKED; uint8_t colonies_update(uint8_t keys, uint8_t pressed) BANKED;
void encounter_enter(void) BANKED; uint8_t encounter_update(uint8_t keys, uint8_t pressed) BANKED;
void end_enter(void) BANKED;       uint8_t end_update(uint8_t keys, uint8_t pressed) BANKED;
void mods_enter(void) BANKED;      uint8_t mods_update(uint8_t keys, uint8_t pressed) BANKED;
void fleet_enter(void) BANKED;   uint8_t fleet_update(uint8_t keys, uint8_t pressed) BANKED;
void diplo_enter(void) BANKED;   uint8_t diplo_update(uint8_t keys, uint8_t pressed) BANKED;
void options_enter(void) BANKED; uint8_t options_update(uint8_t keys, uint8_t pressed) BANKED;
void map_enter(void) BANKED;     uint8_t map_update(uint8_t keys, uint8_t pressed) BANKED;
void setup_enter(void) BANKED;   uint8_t setup_update(uint8_t keys, uint8_t pressed) BANKED;
void council_enter(void) BANKED; uint8_t council_update(uint8_t keys, uint8_t pressed) BANKED;
void trade_enter(void) BANKED;   uint8_t trade_update(uint8_t keys, uint8_t pressed) BANKED;
void battle_enter(void) BANKED;  uint8_t battle_update(uint8_t keys, uint8_t pressed) BANKED;
void intro_enter(void) BANKED;   uint8_t intro_update(uint8_t keys, uint8_t pressed) BANKED;

static uint8_t current;

static void goto_screen(uint8_t id)
{
    current = id;
    DISPLAY_OFF;
    screen_reset();
    if (id == SCR_BATTLE || id == SCR_INTRO) music_duck(1);                                     /* battle scenes play sound effects only */
    else if (id == SCR_COUNCIL) music_play(TRK_COUNCIL);                          /* the vote has its own suspense theme */
    else if (id != SCR_RACE && id != SCR_ENCOUNTER && id != SCR_END) music_play(TRK_OVERWORLD);   /* those two pick their own track */
    switch (id) {
    case SCR_TITLE:   title_enter();   break;
    case SCR_RACE:    race_enter();    break;
    case SCR_GALAXY:  galaxy_enter();  break;
    case SCR_PLANET:  planet_enter();  break;
    case SCR_BUILD:   build_enter();   break;
    case SCR_TECH:    tech_enter();    break;
    case SCR_ORDER:   order_enter();   break;
    case SCR_COLONIES: colonies_enter(); break;
    case SCR_ENCOUNTER: encounter_enter(); break;
    case SCR_END:     end_enter();     break;
    case SCR_MODS:    mods_enter();    break;
    case SCR_FLEET:   fleet_enter();   break;
    case SCR_DIPLO:   diplo_enter();   break;
    case SCR_OPTIONS: options_enter(); break;
    case SCR_MAP:     map_enter();     break;
    case SCR_SETUP:   setup_enter();   break;
    case SCR_COUNCIL: council_enter(); break;
    case SCR_TRADE:   trade_enter();   break;
    case SCR_BATTLE:  battle_enter();  break;
    case SCR_INTRO:   intro_enter();   break;
    }
    DISPLAY_ON;
}

void main(void)
{
    uint8_t keys, prev = 0, pressed, next;
    uint8_t hold = 0;

    DISPLAY_OFF;
    gfx_init();
    options_load();
    music_init();
    music_enable(opt.music);
    sfx_enable(opt.sfx);
    goto_screen(SCR_TITLE);

    while (1) {
        wait_vbl_done();

        keys = joypad();
        pressed = keys & (uint8_t)~prev;

        /* D-pad auto-repeat: after ~16 frames, re-trigger every 4 frames */
        if (keys & 0x0F) {
            if (pressed & 0x0F) {
                hold = 0;
            } else if (keys == prev) {
                hold++;
                if (hold >= 16 && ((hold - 16) & 3) == 0) pressed |= (keys & 0x0F);
            }
        } else {
            hold = 0;
        }
        prev = keys;

        switch (current) {
        case SCR_TITLE:   next = title_update(keys, pressed);   break;
        case SCR_RACE:    next = race_update(keys, pressed);    break;
        case SCR_GALAXY:  next = galaxy_update(keys, pressed);  break;
        case SCR_PLANET:  next = planet_update(keys, pressed);  break;
        case SCR_BUILD:   next = build_update(keys, pressed);   break;
        case SCR_TECH:    next = tech_update(keys, pressed);    break;
        case SCR_ORDER:   next = order_update(keys, pressed);   break;
        case SCR_COLONIES: next = colonies_update(keys, pressed); break;
        case SCR_ENCOUNTER: next = encounter_update(keys, pressed); break;
        case SCR_END:     next = end_update(keys, pressed);     break;
        case SCR_MODS:    next = mods_update(keys, pressed);    break;
        case SCR_FLEET:   next = fleet_update(keys, pressed);   break;
        case SCR_DIPLO:   next = diplo_update(keys, pressed);   break;
        case SCR_MAP:     next = map_update(keys, pressed);     break;
        case SCR_SETUP:   next = setup_update(keys, pressed);   break;
        case SCR_COUNCIL: next = council_update(keys, pressed); break;
        case SCR_TRADE:   next = trade_update(keys, pressed);   break;
        case SCR_BATTLE:  next = battle_update(keys, pressed);  break;
        case SCR_INTRO:   next = intro_update(keys, pressed);   break;
        default:          next = options_update(keys, pressed); break;
        }
        if (next != SCR_STAY) goto_screen(next);
    }
}
