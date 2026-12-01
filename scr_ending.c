#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "intro_data.h"
#include "ending_data.h"

/*
 * Ending cinematics, shown just before the end screen (any key skips).
 *
 *   victory  (conquest or council vote):  the fleet arrives, passes the planet, fireworks, title card
 *   defeat   (lost, or council loss):     the scattered fleet, the last world fades, a flash, title card
 *
 * Eight bars of 128 frames (about 17 s) in four shots of two bars.  Same tricks as the intro in
 * scr_intro.c: planets are pre-shaded tiles, ships/stars/fireworks are sprites, captions sit on the
 * window layer, and the score (ending_data.h) is played by a per-frame player in this file.
 * Build with -DENDTEST for a standalone ROM that loops through all four endings.
 */

#define TB      64
#define NSTAR   20
#define SHOT_LEN 256
#define FILM_LEN 1024
#define PTILE   120
#define NBURST  9
#define BURST0  23          /* OAM slots 23..38 (shot 2: two fireworks of 8 sparks); the title card twinkles 23..28 */

#define PAL_STAR 5
#define PAL_SHIP 6
#define PAL_FLAME 7

static const uint16_t warm_pal[4] = { RGB(1, 1, 5), RGB(15, 5, 3), RGB(28, 14, 4), RGB(31, 27, 15) };
static const uint16_t dead_pal[4] = { RGB(1, 1, 3), RGB(9, 3, 3), RGB(17, 6, 5), RGB(25, 12, 9) };
static const uint16_t ui_pal[4]   = { RGB(1, 1, 5), RGB(8, 8, 15), RGB(17, 21, 29), RGB(30, 30, 31) };
static const uint16_t white_pal[4] = { RGB(31, 31, 31), RGB(31, 31, 31), RGB(31, 31, 31), RGB(31, 31, 31) };
static const uint16_t star_pal[4] = { RGB(0, 0, 0), RGB(8, 8, 15), RGB(17, 21, 29), RGB(30, 30, 31) };
static const uint16_t ship_pal[4] = { RGB(0, 0, 0), RGB(6, 8, 16), RGB(14, 18, 27), RGB(26, 31, 31) };
static const uint16_t flame_pal[4] = { RGB(0, 0, 0), RGB(30, 6, 3), RGB(31, 18, 3), RGB(31, 30, 14) };
static const uint8_t dmg_fade[4] = { 0x1B, 0x6F, 0xBF, 0xFF };

/* captions: [ending][shot][line]; ending 0 conquest, 1 council win, 2 lost, 3 council loss */
static const char *const caps[4][3][2] = {
    { { "THE LAST RIVAL", "FALLS." }, { "NO FLAG BUT", "YOURS FLIES." }, { "THE GALAXY IS", "YOURS." } },
    { { "THE VOTES", "ARE IN." }, { "EVERY RACE", "BOWS TO YOU." }, { "LONG LIVE THE", "SUPREME LEADER!" } },
    { { "THE FLEET IS", "SCATTERED." }, { "THE LAST WORLD", "GOES DARK." }, { "YOUR EMPIRE IS", "A MEMORY." } },
    { { "THE COUNCIL", "HAS SPOKEN." }, { "ANOTHER MAY", "RULE THE GALAXY." }, { "YOUR VOICE IS", "FORGOTTEN." } },
};
static const char *const subs[4] = { "RULER OF THE GALAXY", "SUPREME LEADER", "YOUR EMPIRE IS DUST", "THE COUNCIL RULES." };

static uint16_t t0, t, ts, mt;
static uint8_t shot, is_cgb, flashing, ending, win, cap_n[2], fade, spd_base;
static uint16_t sx[NSTAR];
static uint8_t sy[NSTAR];

/* ------------------------------------------------------------------ helpers */

static void sp(uint8_t n, int16_t x, int16_t y, uint8_t tile, uint8_t prop)
{
    if (x <= -8 || x >= 160 || y <= -8 || y >= 144) { hide_sprite(n); return; }
    set_sprite_tile(n, tile);
    set_sprite_prop(n, prop);
    move_sprite(n, (uint8_t)(x + 8), (uint8_t)(y + 16));
}

static const uint16_t *planet_colors(void) { return win ? warm_pal : dead_pal; }

static void scale_pal(uint16_t *d, const uint16_t *s, uint8_t lvl)       /* darken by lvl/4 */
{
    uint8_t i;
    for (i = 0; i < 4; i++) {
        uint8_t r = (uint8_t)(s[i] & 31), g = (uint8_t)((s[i] >> 5) & 31), b = (uint8_t)((s[i] >> 10) & 31);
        r = (uint8_t)(r * (4 - lvl) / 4); g = (uint8_t)(g * (4 - lvl) / 4); b = (uint8_t)(b * (4 - lvl) / 4);
        d[i] = (uint16_t)(r | (g << 5) | (b << 10));
    }
}

static void apply_fade(uint8_t lvl)
{
    if (lvl == fade) return;
    fade = lvl;
    if (is_cgb) {
        uint16_t p[4];
        scale_pal(p, planet_colors(), lvl);
        pal_load(PAL_BLUE, p);
    } else {
        BGP_REG = dmg_fade[lvl];
    }
}

static void flash(uint8_t on)
{
    if (on == flashing) return;
    flashing = on;
    if (is_cgb) {
        pal_load(PAL_BLUE, on ? white_pal : planet_colors());
        pal_load(PAL_UI, on ? white_pal : ui_pal);
    } else {
        BGP_REG = on ? 0x00 : dmg_fade[fade];
    }
}

static void stars_init(void)
{
    uint8_t i;
    uint16_t s = 0xBEEF;
    for (i = 0; i < NSTAR; i++) {
        s = (uint16_t)(s * 25173u + 13849u);
        sx[i] = (uint16_t)((s >> 4) % 2560u);
        sy[i] = (uint8_t)(18 + i * 5 + ((s >> 13) & 3));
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

/* flagship (OAM 20..26) and four escorts (27..30); fl: 0 engines dead, 1 flame, 2 big flame; ghost: flicker out */
static void fleet(int16_t x, int16_t y, uint8_t fl, uint8_t ghost, uint8_t escorts)
{
    uint8_t i, show = (uint8_t)(!ghost || (t & 7) < 5);
    for (i = 0; i < 6; i++) {
        if (show) sp((uint8_t)(20 + i), x + (i % 3) * 8, y + (i / 3) * 8, (uint8_t)(TB + IT_SHIP + i), PAL_SHIP);
        else hide_sprite((uint8_t)(20 + i));
    }
    if (fl && show) sp(26, x - 8, y + 4, (uint8_t)(TB + (((t >> 2) & 1) ? IT_FLAME_A : IT_FLAME_B)), PAL_FLAME);
    else hide_sprite(26);
    for (i = 0; i < 4; i++) {
        int16_t ex = (int16_t)(x - 10 - (i >> 1) * 18 + (i & 1) * 0);
        int16_t ey = (int16_t)(y + 4 + ((i & 1) ? 22 : -22) + (i >> 1) * ((i & 1) ? 8 : -8));
        if (i < escorts && (!ghost || i != 1 || (t & 15) < 9)) sp((uint8_t)(27 + i), ex, ey, (uint8_t)(TB + IT_TINY), PAL_SHIP);
        else hide_sprite((uint8_t)(27 + i));
    }
}

static void hide_actors(void)
{
    uint8_t i;
    for (i = NSTAR; i < 40; i++) hide_sprite(i);
}

static void place_block(uint8_t base, uint8_t n, uint8_t ox, uint8_t oy)
{
    uint8_t ty, tx, row[10];
    for (ty = 0; ty < n; ty++) {
        for (tx = 0; tx < n; tx++) row[tx] = (uint8_t)(base + ty * n + tx);
        set_bkg_tiles(ox, (uint8_t)(oy + ty), n, 1, row);
    }
    set_pal(ox, oy, n, n, PAL_BLUE);
}

/* ------------------------------------------------------------------ captions + big title (window layer / BG) */

static void cap(uint8_t row, const char *s, uint16_t start, uint8_t pal)
{
    char b[21];
    uint16_t n;
    uint8_t len = (uint8_t)strlen(s);
    if (ts < start) return;
    n = (uint16_t)((ts - start) / 3);
    if (n > len) n = len;
    if (n == cap_n[row]) return;
    cap_n[row] = (uint8_t)n;
    memcpy(b, s, n);
    b[n] = 0;
    win_text((uint8_t)((SCREEN_W - len) >> 1), row, b, pal);
}

/* a 2x2-tile big letter set, built from the font (the title screen's logo only has the letters of ORION GB) */
static uint8_t dbl(uint8_t b)
{
    uint8_t r = 0, i;
    for (i = 0; i < 4; i++) if (b & (uint8_t)(8 >> i)) r |= (uint8_t)(3 << (6 - 2 * i));
    return r;
}

static void big_text(uint8_t x, uint8_t y, const char *s, uint8_t pal)
{
    uint8_t k, r, j, src[16], dst[64], row[2];
    for (k = 0; s[k]; k++) {
        get_bkg_data((uint8_t)(s[k] - 32), 1, src);
        for (r = 0; r < 64; r++) dst[r] = 0;
        for (r = 0; r < 8; r++) {
            uint8_t bits = src[r * 2];
            uint8_t hi = dbl((uint8_t)(bits >> 4)), lo = dbl((uint8_t)(bits & 15));
            uint8_t half = (uint8_t)(r < 4 ? 0 : 2), drow = (uint8_t)((r & 3) * 2);
            for (j = 0; j < 2; j++) {
                uint8_t o = (uint8_t)((drow + j) * 2);
                dst[half * 16 + o] = hi;       dst[half * 16 + o + 1] = hi;
                dst[(half + 1) * 16 + o] = lo; dst[(half + 1) * 16 + o + 1] = lo;
            }
        }
        set_bkg_data((uint8_t)(T_LOGO + k * 4), 4, dst);
        row[0] = (uint8_t)(T_LOGO + k * 4); row[1] = (uint8_t)(T_LOGO + k * 4 + 1);
        set_bkg_tiles((uint8_t)(x + k * 2), y, 2, 1, row);
        row[0] = (uint8_t)(T_LOGO + k * 4 + 2); row[1] = (uint8_t)(T_LOGO + k * 4 + 3);
        set_bkg_tiles((uint8_t)(x + k * 2), (uint8_t)(y + 1), 2, 1, row);
        set_pal((uint8_t)(x + k * 2), y, 2, 2, pal);
    }
}

/* ------------------------------------------------------------------ score player (as in scr_intro.c) */

static const uint8_t *mp[4];
static uint8_t ml[4];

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
        NR41_REG = 0;
        switch (n) {
        case 1:  NR42_REG = 0xA1; NR43_REG = 0x63; break;      /* kick */
        case 2:  NR42_REG = 0x92; NR43_REG = 0x33; break;      /* snare */
        case 3:  NR42_REG = 0x41; NR43_REG = 0x10; break;      /* hat */
        case 4:  NR42_REG = 0x62; NR43_REG = 0x10; break;      /* open hat (cymbal) */
        case 5:  NR42_REG = 0x73; NR43_REG = 0x75; break;      /* rumble */
        case 7:  NR42_REG = 0xF7; NR43_REG = 0x75; break;      /* boom */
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
        if (ml[ch] == 0xFF) continue;
        if (--ml[ch] != 0) continue;
        n = *mp[ch];
        if (n == 0xFF) { ml[ch] = 0xFF; m_note(ch, 0); continue; }
        ml[ch] = mp[ch][1];
        mp[ch] += 2;
        m_note(ch, n);
    }
}

static void m_start(void)
{
    uint8_t i;
    volatile uint8_t *w = (volatile uint8_t *)0xFF30;
    NR12_REG = 0; NR22_REG = 0; NR30_REG = 0; NR42_REG = 0;
    for (i = 0; i < 16; i++) w[i] = intro_wave[i];
    if (win) { mp[0] = vic_lead; mp[1] = vic_harm; mp[2] = vic_bass; mp[3] = vic_noise; }
    else     { mp[0] = def_lead; mp[1] = def_harm; mp[2] = def_bass; mp[3] = def_noise; }
    for (i = 0; i < 4; i++) ml[i] = 1;
    mt = 0;
}

static void m_stop(void)
{
    NR12_REG = 0; NR22_REG = 0; NR30_REG = 0; NR42_REG = 0;
}

/* ------------------------------------------------------------------ shots */

static uint8_t next_shot;

/* takes its argument in next_shot: SDCC (gbz80) reused the register holding the argument after comparing it */
static void begin_shot(void)
{
    uint8_t s = next_shot;
    shot = s;
    cap_n[0] = cap_n[1] = 0;
    DISPLAY_OFF;
    flashing = 0;
    fade = 0;
    if (!is_cgb) BGP_REG = dmg_fade[0];
    screen_reset();
    pal_load(PAL_BLUE, planet_colors());
    spd_base = 3;
    if (s == 3) {
        spd_base = (uint8_t)(win ? 2 : 1);
        if (win) { big_text(3, 5, "VICTORY", PAL_GOLD); text(0, 16, "                    ", PAL_DIM); }
        else     { big_text(4, 5, "DEFEAT", PAL_RED); }
        text((uint8_t)((SCREEN_W - strlen(subs[ending])) >> 1), 9, subs[ending], win ? PAL_GOLD : PAL_DIM);
    } else {
        win_fill(0, 0, SCREEN_W, 2, T_BLANK, PAL_UI);
        win_show(0, 16);
        if (s == 0) {
            if (win) { set_bkg_data(PTILE, 100, intro_p2); place_block(PTILE, 10, 10, 3); spd_base = 6; }
            else     { set_bkg_data(PTILE, 36, intro_p1); place_block(PTILE, 6, 12, 4); spd_base = 2; }
        } else if (s == 1) {
            if (win) { set_bkg_data(PTILE, 36, intro_p1); place_block(PTILE, 6, 12, 4); spd_base = 20; }
            else     { set_bkg_data(PTILE, 9, intro_p0); place_block(PTILE, 3, 14, 6); spd_base = 2; }
        }
    }
    hide_actors();
    move_bkg(0, 0);
    DISPLAY_ON;
}

void ending_enter(void) BANKED
{
    static const uint8_t test_order[4] = { OC_CONQUEST, OC_COUNCIL_WIN, OC_LOST, OC_COUNCIL_LOSS };
    uint8_t oc;
#ifdef ENDTEST
    static uint8_t test_i;
    g.outcome = test_order[test_i++ & 3];
#else
    (void)test_order;
#endif
    oc = g.outcome;
    if (oc == OC_NONE) oc = systems_owned(g.player) ? OC_CONQUEST : OC_LOST;
    ending = (uint8_t)(oc == OC_CONQUEST ? 0 : oc == OC_COUNCIL_WIN ? 1 : oc == OC_LOST ? 2 : 3);
    win = (uint8_t)(ending < 2);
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
    next_shot = 0;
    begin_shot();
}

static void leave(void)
{
    m_stop();
    if (!is_cgb) BGP_REG = 0x1B;
    else { pal_load(PAL_BLUE, warm_pal); pal_load(PAL_UI, ui_pal); }
}

uint8_t ending_update(uint8_t keys, uint8_t pressed) BANKED
{
    int16_t x, y;
    uint8_t want, i;
    const char *const *c;
    (void)keys;

    t = (uint16_t)(sys_time - t0);
    if ((pressed & (J_START | J_A | J_B)) && t > 20) {
        leave();
#ifdef ENDTEST
        return SCR_ENDING;
#else
        return SCR_END;
#endif
    }
    while (mt < t && mt < FILM_LEN + 128) { m_step(); mt++; }

    want = (uint8_t)(t >> 8);
    if (want > 3) want = 3;
    next_shot = want;
    if (next_shot != shot) begin_shot();
    ts = (uint16_t)(t - (uint16_t)shot * SHOT_LEN);
    if (shot == 3) ts = (uint16_t)(t - 3 * SHOT_LEN);
    stars_draw();

    c = caps[ending][shot < 3 ? shot : 2];
    if (shot < 3) {
        cap(0, c[0], 20, win ? PAL_UI : PAL_DIM);
        cap(1, c[1], 130, win ? PAL_GOLD : PAL_RED);
    }

    if (win) {
        switch (shot) {
        case 0:                                          /* the fleet arrives */
            move_bkg((uint8_t)(ts >> 3), 0);
            x = (int16_t)(-34 + ts * 2 / 5);
            y = (int16_t)(60 + (((t >> 3) & 7) > 3 ? 7 - ((t >> 3) & 7) : ((t >> 3) & 7)));
            fleet(x, y, 1, 0, 4);
            break;
        case 1:                                          /* and sweeps past, engines blazing */
            move_bkg((uint8_t)(ts >> 3), 0);
            x = (int16_t)(20 + ts * 3 / 5);
            y = (int16_t)(58 + (((t >> 3) & 7) > 3 ? 7 - ((t >> 3) & 7) : ((t >> 3) & 7)));
            fleet(x, y, 2, 0, 4);
            if (ts >= SHOT_LEN - 14) flash(1);
            break;
        case 2:                                          /* fireworks over a quiet sky */
            hide_actors();
            {
                static const int8_t ddx[8] = { 4, 3, 0, -3, -4, -3, 0, 3 }, ddy[8] = { 0, 3, 4, 3, 0, -3, -4, -3 };
                uint8_t k, j;
                for (k = 0; k < 2; k++) {                /* two fireworks, half a cycle apart */
                    uint16_t u = (uint16_t)(ts + (k ? 0 : 45));
                    uint8_t cyc = (uint8_t)(u / 90), tile, prop = (uint8_t)(k ? PAL_SHIP : PAL_FLAME);
                    int16_t a = (int16_t)(u % 90), cx, cy, r;
                    cx = (int16_t)(30 + (uint8_t)((cyc * 47 + k * 71) % 100));
                    cy = (int16_t)(34 + (uint8_t)((cyc * 31 + k * 43) % 48));
                    r = (int16_t)(a * 3 / 4);
                    if (a < 6) tile = IT_BURST; else if (a < 26) tile = IT_GLINT; else if (a < 52) tile = IT_STAR_DOT; else tile = IT_STAR_DIM;
                    for (j = 0; j < 8; j++) {
                        uint8_t slot = (uint8_t)(BURST0 + k * 8 + j);
                        int16_t px = (int16_t)(cx + ddx[j] * r / 4), py = (int16_t)(cy + ddy[j] * r / 4 + a * a / 220);
                        if (ts < 6 || a >= 64) { hide_sprite(slot); continue; }
                        sp(slot, px, py, (uint8_t)(TB + tile), prop);
                    }
                }
            }
            break;
        default:                                         /* title card */
            hide_actors();
            for (i = 0; i < 6; i++) {
                int16_t gx = (int16_t)(12 + i * 26), gy = (int16_t)(i & 1 ? 100 : 28);
                if (((t >> 4) + i) & 2) sp((uint8_t)(BURST0 + i), gx, gy, (uint8_t)(TB + IT_GLINT), PAL_FLAME);
            }
            if (ts > 300) goto done;
            if (((t >> 5) & 1) == 0) text(5, 14, "PRESS START", PAL_GOLD);
            else text(5, 14, "           ", PAL_GOLD);
            break;
        }
    } else {
        switch (shot) {
        case 0:                                          /* a broken fleet drifts, engines dead */
            move_bkg((uint8_t)(ts >> 4), 0);
            x = (int16_t)(6 + ts / 6);
            y = (int16_t)(56 + (((t >> 4) & 3)));
            fleet(x, y, 0, 1, 2);
            break;
        case 1:                                          /* the last world dims */
            move_bkg((uint8_t)(ts >> 5), 0);
            x = (int16_t)(30 + ts / 6);
            y = (int16_t)(64 + (((t >> 4) & 3)));
            fleet(x, y, 0, 1, 0);
            if (ts > 200) apply_fade(4 - 1);
            else if (ts > 150) apply_fade(2);
            else if (ts > 90) apply_fade(1);
            break;
        case 2:                                          /* one last flash, then only stars */
            hide_actors();
            if (ts < 14) sp(BURST0, 96, 64, (uint8_t)(TB + (ts < 7 ? IT_BURST : IT_GLINT)), PAL_FLAME);
            if (ts < 6) flash(1); else flash(0);
            break;
        default:
            hide_actors();
            if (ts > 300) goto done;
            if (((t >> 5) & 1) == 0) text(5, 14, "PRESS START", PAL_DIM);
            else text(5, 14, "           ", PAL_DIM);
            break;
        }
    }
    return SCR_STAY;
done:
    leave();
#ifdef ENDTEST
    return SCR_ENDING;
#else
    return SCR_END;
#endif
}
