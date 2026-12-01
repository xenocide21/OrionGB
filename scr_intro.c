#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "intro_data.h"

/*
 * Intro cinematic, played when a new game starts (START skips it).
 *
 *   shot 0  deep space: a distant orange world, a tiny ship drifting in
 *   shot 1  approach:   the ship, close to a bigger world
 *   shot 2  the planet: the world fills the view, white-out warp at the end
 *   shot 3  orbit:      the ship crosses the horizon and drops a colony pod
 *   shot 4  title card
 *
 * Everything is drawn in code: the planets are shaded (dithered, banded) a tile at a time while the
 * LCD is off, stars and ships are sprites, and the captions sit on the window layer so the
 * background can scroll under them.  The score in intro_data.h is played by a small per-frame
 * player in this file, so none of it needs the vblank music engine in bank 0.
 */

#define TB      64          /* first sprite tile used by the intro (the game's own sprites use 0..10) */
#define NSTAR   26
#define SHOT_LEN 384        /* three bars of 128 frames */
#define PTILE   120         /* first background tile used for planets */

#define PAL_STAR 5
#define PAL_SHIP 6
#define PAL_FLAME 7

static const uint16_t planet_pal[4] = { RGB(1, 1, 5), RGB(15, 5, 3), RGB(28, 14, 4), RGB(31, 27, 15) };
static const uint16_t white_pal[4]  = { RGB(31, 31, 31), RGB(31, 31, 31), RGB(31, 31, 31), RGB(31, 31, 31) };
static const uint16_t ui_pal[4]     = { RGB(1, 1, 5), RGB(8, 8, 15), RGB(17, 21, 29), RGB(30, 30, 31) };
static const uint16_t star_pal[4]   = { RGB(0, 0, 0), RGB(8, 8, 15), RGB(17, 21, 29), RGB(30, 30, 31) };
static const uint16_t ship_pal[4]   = { RGB(0, 0, 0), RGB(6, 8, 16), RGB(14, 18, 27), RGB(26, 31, 31) };
static const uint16_t flame_pal[4]  = { RGB(0, 0, 0), RGB(30, 6, 3), RGB(31, 18, 3), RGB(31, 30, 14) };

static uint16_t t0, t, mt;
static uint8_t shot, is_cgb, flashing, flashed, landed, cap_n[2];
static uint16_t sx[NSTAR];
static uint8_t sy[NSTAR];
static uint8_t spd_base;

/* ------------------------------------------------------------------ planets (shaded offline by tools/gen_intro.py) */

static void place_block(uint8_t base, uint8_t ntx, uint8_t nty, uint8_t ox, uint8_t oy)
{
    uint8_t ty, tx;
    uint8_t row[10];
    for (ty = 0; ty < nty; ty++) {
        for (tx = 0; tx < ntx; tx++) row[tx] = (uint8_t)(base + ty * ntx + tx);
        set_bkg_tiles(ox, (uint8_t)(oy + ty), ntx, 1, row);
    }
    set_pal(ox, oy, ntx, nty, PAL_BLUE);
}

/* ------------------------------------------------------------------ sprites and effects */

static void sp(uint8_t n, int16_t x, int16_t y, uint8_t tile, uint8_t prop)
{
    if (x <= -8 || x >= 160 || y <= -8 || y >= 144) { hide_sprite(n); return; }
    set_sprite_tile(n, tile);
    set_sprite_prop(n, prop);
    move_sprite(n, (uint8_t)(x + 8), (uint8_t)(y + 16));
}

static void flash(uint8_t on)
{
    if (on == flashing) return;
    flashing = on;
    if (is_cgb) {
        pal_load(PAL_BLUE, on ? white_pal : planet_pal);
        pal_load(PAL_UI, on ? white_pal : ui_pal);
    } else {
        BGP_REG = on ? 0x00 : 0x1B;
    }
}

static void stars_init(void)
{
    uint8_t i;
    uint16_t s = 0xACE1;
    for (i = 0; i < NSTAR; i++) {
        s = (uint16_t)(s * 25173u + 13849u);
        sx[i] = (uint16_t)((s >> 4) % 2560u);
        sy[i] = (uint8_t)(18 + i * 4 + ((s >> 13) & 3));
    }
}

static void stars_draw(void)
{
    uint8_t i, layer = 0;
    for (i = 0; i < NSTAR; i++) {
        uint16_t spd = (uint16_t)(spd_base * (layer + 1));
        uint8_t tile;
        if (++layer == 3) layer = 0;
        if (sx[i] < spd) sx[i] = 2600; else sx[i] -= spd;
        if (spd >= 48) tile = IT_STAR_S8;
        else if (spd >= 24) tile = IT_STAR_S4;
        else tile = (uint8_t)(spd >= 6 ? IT_STAR_DOT : IT_STAR_DIM);
        sp(i, (int16_t)(sx[i] >> 4) - 4, sy[i], (uint8_t)(TB + tile), (uint8_t)(S_BEHIND | PAL_STAR));
    }
}

static void hide_actors(void)
{
    uint8_t i;
    for (i = NSTAR; i < 40; i++) hide_sprite(i);
}

static void draw_ship(int16_t x, int16_t y, uint8_t big_flame)
{
    uint8_t i;
    for (i = 0; i < 6; i++) sp((uint8_t)(28 + i), x + (i % 3) * 8, y + (i / 3) * 8, (uint8_t)(TB + IT_SHIP + i), PAL_SHIP);
    sp(34, x - 8, y + 4, (uint8_t)(TB + (((t >> 2) & 1) ? IT_FLAME_A : IT_FLAME_B)), PAL_FLAME);
    if (big_flame) sp(35, x - 16, y + 4, (uint8_t)(TB + (((t >> 2) & 1) ? IT_FLAME_B : IT_FLAME_A)), PAL_FLAME);
    else hide_sprite(35);
}

/* ------------------------------------------------------------------ captions (window layer) */

static void cap(uint8_t row, const char *s, uint16_t start, uint8_t pal)
{
    char b[21];
    uint16_t n;
    uint8_t len = (uint8_t)strlen(s);
    if (t < start) return;
    n = (uint16_t)((t - start) / 3);
    if (n > len) n = len;
    if (n == cap_n[row]) return;
    cap_n[row] = (uint8_t)n;
    memcpy(b, s, n);
    b[n] = 0;
    win_text((uint8_t)((SCREEN_W - len) >> 1), row, b, pal);
}

/* ------------------------------------------------------------------ score player */

static const uint8_t *mp[4];
static uint8_t ml[4], sweep;

static void m_note(uint8_t ch, uint8_t n)
{
    uint16_t x = n ? intro_pitch[n - 1] : 0;
    switch (ch) {
    case 0:
        if (!n) { NR12_REG = 0; return; }
        NR10_REG = 0; NR11_REG = 0x80; NR12_REG = 0xA6;
        NR13_REG = (uint8_t)(x & 0xFF); NR14_REG = (uint8_t)(0x80 | (x >> 8));
        break;
    case 1:
        if (!n) { NR22_REG = 0; return; }
        NR21_REG = 0x40; NR22_REG = 0x73;
        NR23_REG = (uint8_t)(x & 0xFF); NR24_REG = (uint8_t)(0x80 | (x >> 8));
        break;
    case 2:
        if (!n) { NR30_REG = 0; return; }
        NR30_REG = 0x80; NR31_REG = 0; NR32_REG = 0x20;
        NR33_REG = (uint8_t)(x & 0xFF); NR34_REG = (uint8_t)(0x80 | (x >> 8));
        break;
    default:
        sweep = 0;
        NR41_REG = 0;
        switch (n) {
        case 1:  NR42_REG = 0xA1; NR43_REG = 0x63; break;      /* kick */
        case 2:  NR42_REG = 0x92; NR43_REG = 0x33; break;      /* snare */
        case 3:  NR42_REG = 0x41; NR43_REG = 0x10; break;      /* hat */
        case 4:  NR42_REG = 0x62; NR43_REG = 0x10; break;      /* open hat */
        case 5:  NR42_REG = 0x73; NR43_REG = 0x75; break;      /* rumble */
        case 6:  NR42_REG = 0xF3; NR43_REG = 0x73; sweep = 1; break;   /* whoosh */
        case 7:  NR42_REG = 0xF7; NR43_REG = 0x75; break;      /* boom */
        case 8:  NR42_REG = 0x56; NR43_REG = 0x6C; break;      /* engine thrum */
        default: NR42_REG = 0; return;
        }
        NR44_REG = 0x80;
        break;
    }
}

static void m_step(void)
{
    uint8_t ch, n;
    if (!opt.music) return;
    for (ch = 0; ch < 4; ch++) {
        if (ml[ch] == 0xFF) continue;                    /* finished */
        if (--ml[ch] != 0) continue;
        n = *mp[ch];
        if (n == 0xFF) { ml[ch] = 0xFF; m_note(ch, 0); continue; }
        ml[ch] = mp[ch][1];
        mp[ch] += 2;
        m_note(ch, n);
    }
    if (sweep) {                                         /* whoosh: noise pitch climbs */
        uint8_t s = (uint8_t)(7 - (sweep >> 3));
        NR43_REG = (uint8_t)((s << 4) | 3);
        if (sweep < 60) sweep++;
    }
}

static void m_start(void)
{
    uint8_t i;
    volatile uint8_t *w = (volatile uint8_t *)0xFF30;
    NR12_REG = 0; NR22_REG = 0; NR30_REG = 0; NR42_REG = 0;
    for (i = 0; i < 16; i++) w[i] = intro_wave[i];
    mp[0] = intro_lead; mp[1] = intro_harm; mp[2] = intro_bass; mp[3] = intro_noise;
    for (i = 0; i < 4; i++) ml[i] = 1;
    mt = 0;
}

static void m_stop(void)
{
    NR12_REG = 0; NR22_REG = 0; NR30_REG = 0; NR42_REG = 0;
}

/* ------------------------------------------------------------------ shots */

static void begin_shot(uint8_t s)
{
    uint8_t i;
    shot = s;
    flashed = 0; landed = 0;
    cap_n[0] = cap_n[1] = 0;
    DISPLAY_OFF;
    flashing = 0;
    if (!is_cgb) BGP_REG = 0x1B;
    screen_reset();                                  /* blank map, palettes, sprites, window off */
    pal_load(PAL_BLUE, planet_pal);
    if (s == 4) {
        logo_build();
        logo_draw(5, 4, "ORION", PAL_GOLD);
        logo_draw(8, 7, "GB", PAL_UI);
        text(0, 16, "UNOFFICIAL FAN GAME", PAL_DIM);
        text(0, 17, "NON-COMMERCIAL V1.12", PAL_DIM);
        spd_base = 2;
    } else {
        win_fill(0, 0, SCREEN_W, 2, T_BLANK, PAL_UI);
        win_show(0, 16);
        if (s == 0) {
            set_bkg_data(PTILE, 9, intro_p0);
            place_block(PTILE, 3, 3, 14, 6);
            spd_base = 3;
        } else if (s == 1) {
            set_bkg_data(PTILE, 36, intro_p1);
            place_block(PTILE, 6, 6, 12, 4);
            spd_base = 8;
        } else if (s == 2) {
            set_bkg_data(PTILE, 100, intro_p2);
            place_block(PTILE, 10, 10, 10, 3);
            spd_base = 20;
        } else {
            uint8_t ty, tx, row[20];
            set_bkg_data(PTILE, 120, intro_hz);
            for (ty = 0; ty < 6; ty++) {
                for (tx = 0; tx < 20; tx++) row[tx] = (uint8_t)(PTILE + ty * 20 + tx);
                set_bkg_tiles(0, (uint8_t)(10 + ty), 20, 1, row);
            }
            set_pal(0, 10, 20, 6, PAL_BLUE);
            spd_base = 4;
        }
    }
    for (i = NSTAR; i < 40; i++) hide_sprite(i);
    move_bkg(0, 0);
    DISPLAY_ON;
}

void intro_enter(void) BANKED
{
    is_cgb = (_cpu == CGB_TYPE);
    if (is_cgb) {
        set_sprite_palette(PAL_STAR, 1, star_pal);
        set_sprite_palette(PAL_SHIP, 1, ship_pal);
        set_sprite_palette(PAL_FLAME, 1, flame_pal);
    }
    set_sprite_data(TB, IT_COUNT, intro_tiles);
    stars_init();
    m_start();
    t0 = sys_time;
    t = 0;
    flashing = 0;
    begin_shot(0);
}

static void leave(void)
{
    m_stop();
    flash(0);
    if (!is_cgb) BGP_REG = 0x1B;
    else { pal_load(PAL_BLUE, planet_pal); pal_load(PAL_UI, ui_pal); }
}

uint8_t intro_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint16_t ts;
    int16_t x, y;
    uint8_t want;
    (void)keys;

    if (pressed & (J_START | J_A | J_B)) { leave(); return SCR_GALAXY; }

    t = (uint16_t)(sys_time - t0);
    while (mt < t) { m_step(); mt++; }

    want = 4;
    if (t < 9 * 128) want = 2;
    if (t < 6 * 128) want = 1;
    if (t < 3 * 128) want = 0;
    if (t >= 12 * 128) want = 4; else if (t >= 9 * 128) want = 3;
    if (want != shot) begin_shot(want);
    ts = (uint16_t)(t - (uint16_t)shot * SHOT_LEN);
    stars_draw();
    hide_sprite(39);

    switch (shot) {
    case 0:
        move_bkg(0, 0);
        cap(0, "THE ORION ARM.", 24, PAL_UI);
        cap(1, "A THOUSAND WORLDS.", 150, PAL_GOLD);
        /* a tiny ship drifts in from the left toward the world */
        x = (int16_t)(-10 + (ts > 140 ? (ts - 140) / 3 : 0));
        sp(39, x, 70, (uint8_t)(TB + IT_TINY), PAL_SHIP);
        break;
    case 1:
        move_bkg((uint8_t)(ts >> 3), 0);
        cap(0, "SIX RACES.", 20, PAL_UI);
        cap(1, "ONE GALAXY.", 150, PAL_GOLD);
        x = (int16_t)(-26 + (ts < 120 ? ts / 2 : 60 + (ts - 120) / 16));
        y = (int16_t)(62 + (((t >> 3) & 7) > 3 ? 7 - ((t >> 3) & 7) : ((t >> 3) & 7)));
        draw_ship(x, y, 0);
        break;
    case 2:
        move_bkg((uint8_t)(ts >> 3), 0);
        cap(0, "ONLY ONE WILL", 20, PAL_UI);
        cap(1, "RULE IT ALL.", 150, PAL_GOLD);
        x = (int16_t)(22 + (ts >> 4));
        y = (int16_t)(56 + (((t >> 3) & 7) > 3 ? 7 - ((t >> 3) & 7) : ((t >> 3) & 7)));
        draw_ship(x, y, 1);
        if (ts >= SHOT_LEN - 14) flash(1);
        break;
    case 3:
        cap(0, "YOUR EMPIRE", 20, PAL_UI);
        cap(1, "BEGINS HERE.", 190, PAL_GOLD);
        x = (int16_t)(-26 + ts * 2 / 5);
        y = (int16_t)(34 + (((t >> 4) & 3)));
        if (ts < 168) {
            draw_ship(x, y, 0);
        } else {
            draw_ship(x, y, 0);
        }
        /* the colony pod: released at ts 156, lands at ts 228 */
        if (ts >= 156 && ts < 228) {
            int16_t f = (int16_t)(ts - 156);
            int16_t px = (int16_t)(-26 + 156 * 2 / 5 + 16);
            int16_t y0 = 44, y1 = 80;
            int16_t u = (int16_t)(f * f / 81);
            sp(36, px, (int16_t)(y0 + (int16_t)((y1 - y0) * u / 64)), (uint8_t)(TB + IT_POD), PAL_FLAME);
        } else if (ts >= 228 && ts < 238) {
            sp(36, 52, 80, (uint8_t)(TB + IT_BURST), PAL_FLAME);
            if (!landed) { landed = 1; flash(1); }
            if (ts >= 232) flash(0);
        } else if (ts >= 238) {
            sp(36, 52, 80, (uint8_t)(TB + IT_GLINT), PAL_FLAME);
            sp(37, 84, 92, (uint8_t)(TB + (((t >> 4) & 1) ? IT_GLINT : IT_STAR_DOT)), PAL_FLAME);
            flash(0);
        }
        break;
    default:
        if (((t >> 5) & 1) == 0) text(5, 12, "PRESS START", PAL_GOLD);
        else text(5, 12, "           ", PAL_GOLD);
        break;
    }
    return SCR_STAY;
}
