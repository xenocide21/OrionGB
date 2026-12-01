#ifndef GFX_H
#define GFX_H

#include <gb/gb.h>
#include <stdint.h>

/*
 * BG tile ids
 *   0..95   GBDK IBM font, ASCII 32..127 (tile = ch - 32)
 *   96..118 UI tiles from tiles_data.h (order = tools/gen_tiles.py)
 *   128..   title logo (built at runtime from the font, 2x size)
 */
#define T_BLANK     0
#define T_HLINE     96
#define T_VLINE     97
#define T_CORNER_TL 98
#define T_CORNER_TR 99
#define T_CORNER_BL 100
#define T_CORNER_BR 101
#define T_TEE_DOWN  102
#define T_TEE_UP    103
#define T_STAR_S    104
#define T_STAR_M    105
#define T_STAR_L    106
#define T_DUST1     107
#define T_DUST2     108
#define T_DOT       109
#define T_BAR0      110     /* 110..118 = 0..8 px filled */
#define T_LOGO      128
#define T_ART       128     /* planet / Saturn art (screen-specific, shares ids with the logo) */

/* BG palettes (CGB). Color 3 is the "ink", color 0 the background. */
#define PAL_UI      0   /* white text on dark blue */
#define PAL_DIM     1   /* grey text / neutral stars */
#define PAL_GREEN   2   /* your planets */
#define PAL_BLUE    3   /* friendly planets */
#define PAL_RED     4   /* enemy planets */
#define PAL_GOLD    5   /* titles, highlights */
#define PAL_HILITE  6   /* selected row: dark text on light bar */
#define PAL_HEAD    7   /* header / footer bars */

#define SCREEN_W 20
#define SCREEN_H 18

void gfx_init(void);
void screen_reset(void);     /* clear BG map, hide window + sprites. Call with the LCD off. */

/* ---- Background layer ---- */
void text(uint8_t x, uint8_t y, const char *s, uint8_t pal);
void text_w(uint8_t x, uint8_t y, const char *s, uint8_t w, uint8_t pal);    /* left-aligned, padded */
void text_rw(uint8_t x, uint8_t y, const char *s, uint8_t w, uint8_t pal);   /* right-aligned in w */
void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t tile, uint8_t pal);
void set_pal(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t pal);
void theme_base(uint8_t race);                          /* race theme that screen_reset starts every screen with */
void theme_use(uint8_t race);                           /* switch the whole BG palette set to a race's theme now (CGB) */
void pal_load(uint8_t slot, const uint16_t *colors4);   /* override one BG palette (CGB); reset on screen_reset */
uint16_t race_color(uint8_t race);                   /* the race's map/ship colour */
void bg_flash(uint16_t c);                          /* tint every BG palette's background (CGB), e.g. a hit flash */
void bg_flash_end(void);
void pal_ink(uint8_t slot, uint16_t ink);   /* BG palette = the current theme's background/lines with a different ink colour (CGB) */
void spr_pal_load(uint8_t slot, const uint16_t *colors4);   /* override one OBJ palette (CGB) */
void spr_pal_reset(void);                                   /* restore the standard OBJ palettes */
void put_tile(uint8_t x, uint8_t y, uint8_t tile, uint8_t pal);
void hline(uint8_t x, uint8_t y, uint8_t w);
void vline(uint8_t x, uint8_t y, uint8_t h);
extern const uint8_t sl_pal[5];   /* palette per production slider: SHIP DEF IND ECO TECH */
void bar(uint8_t x, uint8_t y, uint8_t w, uint8_t pct, uint8_t pal);
void header(const char *title, uint16_t turn);     /* turn 0 = no turn counter */
void header_turn(uint16_t turn);
void footer(const char *s);

/* ---- Window layer (popups) ---- */
void win_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t tile, uint8_t pal);
void win_text(uint8_t x, uint8_t y, const char *s, uint8_t pal);
void win_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h);
void win_show(uint8_t x_tile, uint8_t y_tile);     /* top-left of the window, in screen tiles */
void win_hide(void);

/* ---- Sprites ---- */
void cursor_show(uint8_t tile_x, uint8_t tile_y);
void cursor_hide(void);
void ship_show(uint8_t slot, uint8_t px, uint8_t py, uint8_t pal, uint8_t frame);
void ship_hide(uint8_t slot);
void spr_put(uint8_t n, uint8_t px, uint8_t py, uint8_t tile, uint8_t prop);   /* prop: palette 0..4 | S_FLIP | S_BEHIND */
void spr_hide(uint8_t n);

/* sprite tiles (tiles_data.h cursor_tile order) */
#define SPR_TILES   14
#define ST_CURSOR   0
#define ST_SHIP_A   1
#define ST_SHIP_B   2
#define ST_FIGHTER  3
#define ST_DESTROY  4
#define ST_CRUISER  5
#define ST_LASER    6
#define ST_BOOM1    7
#define ST_BOOM2    8
#define ST_BOOM3    9
#define ST_TURRET   10
#define ST_MOON_L   11   /* title-screen moons */
#define ST_MOON_M   12
#define ST_MOON_S   13
#define S_FLIP      0x20    /* mirror horizontally */
#define S_BEHIND    0x80    /* drawn behind non-black background (planets) */

/* ---- Misc ---- */
void logo_build(void) BANKED;                              /* LCD must be off */
void logo_draw(uint8_t x, uint8_t y, const char *s, uint8_t pal);   /* each char = 2x2 tiles */
char *fmt_u(char *d, uint16_t v);
char *fmt_tenths(char *d, uint16_t v);

#endif
