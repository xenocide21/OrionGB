#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* Fleet list (yours). A = show the fleet's system on the galaxy map. */

#define VISIBLE 8
#define LIST_Y  3

static uint8_t idx[MAX_FLEETS];   /* indices into g.fleets of your fleets */
static uint8_t count;
static uint8_t cur;               /* position in idx[] */
static uint8_t top;               /* first visible position */

static void build_list(void)
{
    uint8_t i;
    count = 0;
    for (i = 0; i < MAX_FLEETS; i++) {
        if (fleet_total(&g.fleets[i]) && g.fleets[i].owner == g.player) idx[count++] = i;
    }
}

static void draw_row(uint8_t pos)
{
    uint8_t y = LIST_Y + (pos - top);
    uint8_t pal = (pos == cur && pos < count) ? PAL_HILITE : PAL_UI;
    Fleet *f;
    char b[10];

    fill(0, y, SCREEN_W, 1, T_BLANK, pal);
    if (pos >= count) return;
    f = &g.fleets[idx[pos]];
    if (pos == cur) put_tile(0, y, '>' - 32, pal);
    strcpy(b, "FLT ");
    fmt_u(b + 4, (uint16_t)(idx[pos] + 1));
    text(2, y, b, pal);
    if (f->dest == NO_DEST) text_w(9, y, sys_name[f->loc], 8, pal);
    else { text(9, y, ">", pal == PAL_HILITE ? pal : PAL_BLUE); text_w(10, y, sys_name[f->dest], 7, pal == PAL_HILITE ? pal : PAL_BLUE); }
    fmt_u(b, fleet_total(f));
    text_rw(17, y, b, 2, pal == PAL_HILITE ? pal : PAL_GOLD);
}

static void draw_detail(void)
{
    char b[16];
    Fleet *f;

    if (!count) {
        text(1, 3, "YOU HAVE NO FLEETS.", PAL_DIM);
        return;
    }
    f = &g.fleets[idx[cur]];
    strcpy(b, "FLEET ");
    fmt_u(b + 6, (uint16_t)(idx[cur] + 1));
    text_w(1, 12, b, 18, PAL_GOLD);
    text(1, 13, f->dest == NO_DEST ? "AT" : "FROM", PAL_DIM);
    text_w(6, 13, sys_name[f->loc], 13, PAL_UI);
    if (f->dest == NO_DEST) {
        text_w(1, 14, "IDLE - A:ORDERS", 19, PAL_DIM);
    } else {
        char c[20];
        strcpy(c, "TO ");
        strncat(c, sys_name[f->dest], 9);
        strcat(c, " ");
        fmt_u(c + strlen(c), f->eta);
        strcat(c, f->eta == 1 ? "T" : "T");
        text_w(1, 14, c, 19, PAL_BLUE);
    }
    {
        char c[34], nm[12];
        uint8_t t, k = 0, shown = 0;
        for (t = 0; t < NUM_SHIPS; t++) {
            if (!f->n[t]) continue;
            if (shown == 4) { c[k++] = '.'; c[k++] = '.'; break; }
            k = (uint8_t)(fmt_u(c + k, f->n[t]) - c);
            design_name(f->owner, t, nm);
            nm[3] = 0;
            strcpy(c + k, nm);
            k = (uint8_t)(k + strlen(nm));
            c[k++] = ' ';
            shown++;
        }
        c[k] = 0;
        text_w(1, 15, c, 19, PAL_GREEN);
    }
    {
        char c[24];
        uint16_t mh = fleet_maxhp(f);
        uint8_t pct = (uint8_t)(mh ? 100 - (uint32_t)f->wound * 100 / mh : 100);
        if (f->wound || f->ammo < 100) {
            strcpy(c, "HULL ");
            fmt_u(c + 5, pct);
            strcat(c, "% AMMO ");
            fmt_u(c + strlen(c), f->ammo);
            strcat(c, "%");
            text_w(1, 16, c, 19, (f->wound || f->ammo < 30) ? PAL_RED : PAL_GOLD);
        } else {
            text_w(1, 16, "", 19, PAL_UI);
        }
    }
}

void fleet_enter(void) BANKED
{
    uint8_t i;
    build_list();
    cur = 0;
    top = 0;

    header("FLEETS", g.turn);
    text(2, 2, "FLEET", PAL_DIM);
    text(9, 2, "AT", PAL_DIM);
    text(15, 2, "SHIPS", PAL_DIM);
    for (i = 0; i < VISIBLE; i++) draw_row(i);
    hline(0, 11, SCREEN_W);
    draw_detail();
    footer(count ? "A:ORDERS  B:BACK" : "B:BACK");
}

uint8_t fleet_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = cur, old_top = top, i;
    (void)keys;

    if (pressed & J_B) return SCR_GALAXY;
    if (!count) return SCR_STAY;

    if ((pressed & J_UP) && cur > 0) cur--;
    if ((pressed & J_DOWN) && cur + 1 < count) cur++;
    if (cur < top) top = cur;
    if (cur >= top + VISIBLE) top = (uint8_t)(cur - VISIBLE + 1);

    if (top != old_top) {
        for (i = 0; i < VISIBLE; i++) draw_row(top + i);
    } else if (cur != old) {
        draw_row(old);
        draw_row(cur);
    }
    if (cur != old) draw_detail();

    if (pressed & J_A) {
        Fleet *f = &g.fleets[idx[cur]];
        uint8_t t;
        if (f->dest != NO_DEST) return SCR_STAY;       /* already under way */
        ord.active = 0;
        ord.fleet = idx[cur];
        for (t = 0; t < NUM_SHIPS; t++) ord.cnt[t] = f->n[t];
        g.sel = f->loc;
        return SCR_ORDER;
    }
    return SCR_STAY;
}
