#ifndef ART_H
#define ART_H

#include <stdint.h>
#include <gb/gb.h>

/* 4x4-tile planet illustration; recolors palette slot `pal` for this screen. */
void art_planet(uint8_t x, uint8_t y, uint8_t type, uint8_t pal) BANKED;
/* 9x8-tile ringed planet (title screen). */
uint8_t saturn_spin(uint8_t frame, uint8_t pos, uint8_t n) BANKED;   /* Saturn rotation: copy tiles of one frame */
void planet_spin_reset(void) BANKED;            /* rotating planet art (planet and battle screens) */
void planet_spin_tick(uint8_t type) BANKED;
void moons_init(void) BANKED;
void moons_step(void) BANKED;
void art_saturn(uint8_t x, uint8_t y, uint8_t pal) BANKED;

/* 4x4-tile race portrait (race id), recolors palette slot `pal`. */
void art_portrait(uint8_t x, uint8_t y, uint8_t race, uint8_t pal) BANKED;
/* Face variant for an attitude 0..100 (hostile / neutral / friendly). */
void art_mood(uint8_t race, uint8_t attitude) BANKED;

#endif
