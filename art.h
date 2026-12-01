#ifndef ART_H
#define ART_H

#include <stdint.h>
#include <gb/gb.h>

/* 4x4-tile planet illustration; recolors palette slot `pal` for this screen. */
void art_planet(uint8_t x, uint8_t y, uint8_t type, uint8_t pal) BANKED;
/* 9x8-tile ringed planet (title screen). */
void art_saturn(uint8_t x, uint8_t y, uint8_t pal) BANKED;

/* 4x4-tile race portrait (race id), recolors palette slot `pal`. */
void art_portrait(uint8_t x, uint8_t y, uint8_t race, uint8_t pal) BANKED;

#endif
