#pragma bank 255
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"
#include "art.h"
#include "music.h"

/* Battle scene: replays one of this turn's fights (game.c records them in battles[]).
 * Your force sits left of the planet, theirs right; bolts fly across behind the planet, explosions
 * mark the damage, and the health bars and counts follow the recorded rounds. A skips to the result
 * (then on to the next battle), START leaves the scenes. Sound effects only; the tune is ducked. */

enum { PH_INTRO, PH_FIRE, PH_HIT, PH_HOLD, PH_END };
#define T_INTRO 44
#define T_FIRE  34
#define T_HIT   26
#define T_HOLD  20

/* OAM slots */
#define S_L   1      /* 1..8   your ships */
#define S_R   9      /* 9..16  their ships */
#define S_LB  17     /* 17..19 your bolts */
#define S_RB  20     /* 20..22 their bolts */
#define S_BM  23     /* 23..26 explosions (2 per side) */
#define S_TU  27     /* 27..30 base turrets */

static Battle *b;
static uint8_t phase, rnd, fr, shown;
static uint8_t ic[2][3], nic[2];            /* icons per warship type, total, for each side */
static uint8_t ix[2][8], iy[2][8], itile[2][8];

static const uint8_t type_tile[3] = { ST_FIGHTER, ST_DESTROY, ST_CRUISER };
static const char *const tname[3] = { "FIGHTR", "DESTRY", "CRUISR" };

/* Ships are drawn in their race's colour (OBJ palettes 5 and 6); palette 7 animates explosions. */
#define PAL_EFFECT 7
static uint8_t side_pal(uint8_t side) { return side ? 6 : 5; }

static void side_pal_load(uint8_t side, uint8_t flash)
{
    uint16_t c[4], ink = race_color(side ? b->foe : g.player);
    uint8_t r = (uint8_t)(ink & 31), gg = (uint8_t)((ink >> 5) & 31), bb = (uint8_t)((ink >> 10) & 31);
    c[0] = 0;
    if (flash) { c[1] = RGB(24, 24, 28); c[2] = RGB(30, 30, 31); c[3] = RGB(31, 31, 31); }
    else {
        c[1] = ink; c[2] = ink;
        c[3] = RGB(r + (31 - r) * 2 / 3, gg + (31 - gg) * 2 / 3, bb + (31 - bb) * 2 / 3);
    }
    spr_pal_load(side_pal(side), c);
}

static const uint16_t expl_pal[4][3] = {          /* explosion palette over time: white-hot, yellow, red, ember */
    { RGB(31, 18, 3), RGB(31, 27, 8),  RGB(31, 31, 24) },
    { RGB(28, 10, 2), RGB(31, 19, 4),  RGB(31, 28, 10) },
    { RGB(18,  4, 2), RGB(28, 10, 2),  RGB(31, 19, 4)  },
    { RGB( 8,  2, 2), RGB(18,  4, 2),  RGB(26,  9, 3)  }
};
static void expl_pal_load(uint8_t f)
{
    uint16_t c[4];
    c[0] = 0; c[1] = expl_pal[f][0]; c[2] = expl_pal[f][1]; c[3] = expl_pal[f][2];
    spr_pal_load(PAL_EFFECT, c);
}

static char *put_u(char *d, uint16_t v) { return fmt_u(d, v); }

/* work out how many icons (max 8) stand for the ships of one side */
static void layout(uint8_t side, const BSnap *s)
{
    uint8_t c[4], total, i, k, n = 0, sum, big;
    c[0] = s->n[0]; c[1] = s->n[1]; c[2] = s->n[2]; c[3] = s->n[3];
    total = (uint8_t)(c[0] + c[1] + c[2] + c[3]);
    sum = 0;
    for (i = 0; i < 4; i++) {
        uint8_t v = 0;
        if (c[i]) v = total > 8 ? (uint8_t)(((uint16_t)c[i] * 8 + total - 1) / total) : c[i];
        c[i] = v;
        sum = (uint8_t)(sum + v);
    }
    while (sum > 8) {                                   /* trim the biggest group */
        big = 0;
        for (i = 1; i < 4; i++) if (c[i] > c[big]) big = i;
        c[big]--; sum--;
    }
    for (i = 0; i < 3; i++) ic[side][i] = c[i];
    for (i = 0; i < 4; i++) {
        for (k = 0; k < c[i]; k++) {
            uint8_t col = (uint8_t)(n & 1), row = (uint8_t)(n >> 1);
            ix[side][n] = (uint8_t)(side ? 120 + col * 14 : 8 + col * 14);
            iy[side][n] = (uint8_t)(18 + row * 9);
            itile[side][n] = (i < 3) ? type_tile[i] : ST_SHIP_A;
            n++;
        }
    }
    nic[side] = n;
}

static void draw_ships(uint8_t bob)
{
    uint8_t side, i;
    for (side = 0; side < 2; side++) {
        for (i = 0; i < 8; i++) {
            uint8_t slot = (uint8_t)((side ? S_R : S_L) + i);
            if (i < nic[side]) {
                uint8_t dy = (uint8_t)(((bob >> 3) + i) & 1);
                spr_put(slot, ix[side][i], (uint8_t)(iy[side][i] + dy), itile[side][i],
                        (uint8_t)(side_pal(side) | (side ? S_FLIP : 0)));
            } else spr_hide(slot);
        }
    }
}

static void draw_turrets(const BSnap *p, const BSnap *h)
{
    uint8_t i, n = 0, side = 0;
    if (b->owner == g.player) { n = p->bases; side = 0; }
    else if (b->owner == b->foe) { n = h->bases; side = 1; }
    if (n > 4) n = 4;
    for (i = 0; i < 4; i++) {
        if (i < n) spr_put((uint8_t)(S_TU + i), (uint8_t)(side ? 98 : 54), (uint8_t)(20 + i * 7), ST_TURRET,
                           (uint8_t)(side_pal(side) | (side ? S_FLIP : 0)));
        else spr_hide((uint8_t)(S_TU + i));
    }
}

static void hide_fx(void)
{
    uint8_t i;
    for (i = S_LB; i < S_TU; i++) spr_hide(i);
}

static void panel_side(uint8_t x, uint8_t side, const BSnap *s)
{
    char t[16];
    uint8_t pal = side ? PAL_RED : PAL_GREEN, i, race = side ? b->foe : g.player;
    uint8_t owner_side = (uint8_t)((side == 0 && b->owner == g.player) || (side == 1 && b->owner == b->foe));
    text_w(x, 9, race_info[race].name, 10, pal);
    bar(x, 10, 9, s->hp, pal);
    for (i = 0; i < 3; i++) {
        strcpy(t, tname[i]);
        text_w(x, (uint8_t)(11 + i), t, 10, s->n[i] ? PAL_UI : PAL_DIM);
        put_u(t, s->n[i]);
        text_rw((uint8_t)(x + 6), (uint8_t)(11 + i), t, 3, s->n[i] ? PAL_UI : PAL_DIM);
    }
    {
        strcpy(t, "SUPPORT ");
        put_u(t + 8, s->n[3]);
        text_w(x, 14, t, 10, s->n[3] ? PAL_UI : PAL_DIM);
    }
    if (owner_side) {
        strcpy(t, "BASES ");
        put_u(t + 6, s->bases);
        text_w(x, 15, t, 10, PAL_GOLD);
    } else {
        text_w(x, 15, b->owner == NO_OWNER ? "IN ORBIT" : "ATTACKER", 10, PAL_DIM);
    }
}

static void show_snap(uint8_t k)
{
    shown = k;
    panel_side(0, 0, &b->p[k]);
    panel_side(10, 1, &b->h[k]);
    layout(0, &b->p[k]);
    layout(1, &b->h[k]);
    draw_turrets(&b->p[k], &b->h[k]);
    draw_ships(fr);
}

static void status(const char *s, uint8_t pal)
{
    text_w(0, 16, "", 20, PAL_UI);
    text((uint8_t)((20 - strlen(s)) / 2), 16, s, pal);
}

static void show_result(void)
{
    hide_fx();
    show_snap(b->rounds);
    if (b->result == 1) {
        status(b->owner == g.player ? "ATTACK REPELLED!" : "VICTORY!", PAL_GREEN);
        sfx(SFX_WIN);
    } else if (b->result == 2) {
        status("DEFEAT!", PAL_RED);
        sfx(SFX_LOSE);
    } else {
        status("NEITHER SIDE YIELDS", PAL_GOLD);
    }
    footer((uint8_t)(battle_pos + 1) < n_battles ? "A:NEXT BATTLE" : "A:CONTINUE");
    phase = PH_END;
}

void battle_enter(void) BANKED
{
    char t[24];
    uint8_t n;
    Planet *p;
    b = &battles[battle_pos];
    p = &g.planets[b->sys];

    header("BATTLE", g.turn);
    strcpy(t, sys_name[b->sys]);
    text(1, 1, t, PAL_GOLD);
    n = (uint8_t)(fmt_u(t, (uint16_t)(battle_pos + 1)) - t);
    t[n++] = '/';
    fmt_u(t + n, n_battles);
    text_rw(15, 1, t, 4, PAL_DIM);

    art_planet(8, 3, p->type, PAL_BLUE);
    planet_spin_reset();
    if (b->owner == NO_OWNER) text(5, 7, "OPEN SPACE", PAL_DIM);
    else {
        strcpy(t, race_info[b->owner].name);
        text((uint8_t)((20 - strlen(t)) / 2), 7, t, b->owner == g.player ? PAL_GREEN : PAL_RED);
    }
    hline(0, 8, SCREEN_W);
    footer("A:SKIP  START:END");

    side_pal_load(0, 0);
    side_pal_load(1, 0);
    expl_pal_load(0);
    phase = PH_INTRO; rnd = 0; fr = 0;
    status("FLEETS ENGAGE", PAL_GOLD);
    show_snap(0);
}

static uint8_t finish(void)
{
    uint8_t n;
    hide_fx();
    bg_flash_end();
    spr_pal_reset();
    music_duck(0);
    n_battles = 0;
    n = turn_followup();
    return (n == SCR_STAY) ? SCR_GALAXY : n;
}

static void do_bolts(void)
{
    uint8_t side, j, t, x;
    for (side = 0; side < 2; side++) {
        for (j = 0; j < 3; j++) {
            uint8_t slot = (uint8_t)((side ? S_RB : S_LB) + j);
            uint8_t from = (uint8_t)(j < nic[side] ? j : 0);
            if (!nic[side] || fr < j * 7 || (uint8_t)(fr - j * 7) > 28) { spr_hide(slot); continue; }
            t = (uint8_t)(fr - j * 7);
            x = (uint8_t)(side ? ix[1][from] - 4 - t * 3 : ix[0][from] + 10 + t * 3);
            spr_put(slot, x, (uint8_t)(iy[side][from] + 1), ST_LASER,
                    (uint8_t)(side_pal(side) | S_BEHIND | (side ? S_FLIP : 0)));
        }
        /* muzzle flashes at the front of the first two ships as each volley starts */
        for (j = 0; j < 2; j++) {
            uint8_t slot = (uint8_t)(S_BM + side * 2 + j);
            if (j < nic[side] && ((fr < 4) || (fr >= 7 && fr < 11)) && (j == 0 || fr >= 2))
                spr_put(slot, (uint8_t)(side ? ix[1][j] - 5 : ix[0][j] + 9), (uint8_t)(iy[side][j] + 1), ST_BOOM1,
                        (uint8_t)(PAL_EFFECT | (side ? S_FLIP : 0)));
            else spr_hide(slot);
        }
    }
}

static void do_booms(void)
{
    uint8_t side, k, f = (uint8_t)(fr / 6);
    uint8_t tile = (f == 0) ? ST_BOOM1 : (f == 1) ? ST_BOOM2 : (f == 2 || f == 3) ? ST_BOOM3 : 0;
    uint8_t flash_now = (uint8_t)((fr >= 2 && fr <= 3) || (fr >= 6 && fr <= 7));
    uint8_t hurt_mask = 0;
    expl_pal_load(f < 4 ? f : 3);
    for (side = 0; side < 2; side++) {
        const BSnap *a = side ? &b->h[rnd - 1] : &b->p[rnd - 1];
        const BSnap *c = side ? &b->h[rnd] : &b->p[rnd];
        uint8_t hurt = (uint8_t)(c->hp < a->hp);
        if (hurt) hurt_mask |= (uint8_t)(1 << side);
        side_pal_load(side, (uint8_t)(hurt && flash_now));         /* the damaged side's ships flash white */
        for (k = 0; k < 2; k++) {
            uint8_t slot = (uint8_t)(S_BM + side * 2 + k);
            if (hurt && tile && nic[side] > k)
                spr_put(slot, (uint8_t)(ix[side][k] + 2), (uint8_t)(iy[side][k] - 1 + k), tile, PAL_EFFECT);
            else spr_hide(slot);
        }
    }
    /* a brief tint over the whole screen when the hit lands: reddish if you were hit, amber otherwise */
    if (fr == 2 && hurt_mask) bg_flash((hurt_mask & 1) ? RGB(9, 2, 2) : RGB(8, 6, 2));
    if (fr == 5) bg_flash_end();
}

uint8_t battle_update(uint8_t keys, uint8_t pressed) BANKED
{
    (void)keys;
    planet_spin_tick(g.planets[b->sys].type);
    if (pressed & J_START) return finish();
    if (phase == PH_END) {
        fr++;
        draw_ships(fr);
        if (pressed & (J_A | J_B)) {
            if ((uint8_t)(battle_pos + 1) < n_battles) { battle_pos++; return SCR_BATTLE; }
            return finish();
        }
        return SCR_STAY;
    }
    if (pressed & (J_A | J_B)) { show_result(); return SCR_STAY; }

    fr++;
    switch (phase) {
    case PH_INTRO:
        draw_ships(fr);
        if (fr == 1) sfx(SFX_ROUND);
        if (fr >= T_INTRO) {
            if (!b->rounds) { show_result(); break; }
            phase = PH_FIRE; rnd = 1; fr = 0;
            status("ROUND 1", PAL_UI);
        }
        break;
    case PH_FIRE:
        draw_ships(fr);
        do_bolts();
        if (fr == 0 || fr == 7 || fr == 14) sfx(SFX_LASER);
        if (fr >= T_FIRE) { phase = PH_HIT; fr = 0; hide_fx(); }
        break;
    case PH_HIT:
        if (fr == 1) {
            show_snap(rnd);
            sfx(SFX_BOOM);
        }
        if (fr == 4) sfx(SFX_HIT);
        draw_ships(fr);
        if (fr > 1) do_booms();
        if (fr >= T_HIT) { phase = PH_HOLD; fr = 0; hide_fx(); show_snap(rnd); }
        break;
    case PH_HOLD:
        draw_ships(fr);
        if (fr >= T_HOLD) {
            if (rnd < b->rounds) {
                char t[10];
                rnd++; phase = PH_FIRE; fr = 0;
                strcpy(t, "ROUND ");
                fmt_u(t + 6, rnd);
                status(t, PAL_UI);
            } else show_result();
        }
        break;
    }
    return SCR_STAY;
}
