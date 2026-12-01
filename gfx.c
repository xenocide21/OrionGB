#include <gb/gb.h>
#include <gb/cgb.h>
#include <gbdk/font.h>
#include <string.h>

#include "gfx.h"
#include "game.h"
#include "tiles_data.h"

static uint8_t is_cgb;

/* ---- Palettes ------------------------------------------------------------
 * Each row: color0 (bg), color1 (lines), color2 (accent), color3 (ink).
 * RGB() takes 0..31 per channel.
 */
/* Race themes (CGB): every race has its own interface colors. The chrome (background, frame lines, header bar,
 * selection bar, gold accents) follows the race; green / blue / red keep their meaning (yours / friendly or info /
 * enemy or bad) on every theme. Terran is the original look. */
typedef struct {
    palette_color_t bg, line, light, ink, dim, accent, head0, head1, headl;
} Theme;

static const Theme themes[6] = {
    /* Terran    navy + gold   */ { RGB( 1, 1, 5), RGB( 8, 8,15), RGB(17,21,29), RGB(30,30,31), RGB(19,19,25), RGB(31,27, 6), RGB( 7, 7,14), RGB(12,12,20), RGB(20,22,28) },
    /* Cogwright steel + amber */ { RGB( 1, 4, 5), RGB( 6,12,14), RGB(14,24,26), RGB(28,31,31), RGB(16,22,23), RGB(31,20, 3), RGB( 4, 9,11), RGB( 8,15,18), RGB(18,26,28) },
    /* Sskar     emerald + sun */ { RGB( 1, 5, 2), RGB( 7,14, 7), RGB(16,27,14), RGB(29,31,27), RGB(17,23,16), RGB(30,29, 4), RGB( 5,11, 5), RGB( 9,17, 9), RGB(19,28,16) },
    /* Ursari    umber + honey */ { RGB( 4, 2, 1), RGB(13, 8, 4), RGB(24,17,10), RGB(31,29,24), RGB(23,18,13), RGB(31,27, 8), RGB(11, 6, 3), RGB(17,11, 6), RGB(27,20,13) },
    /* Panthari  violet + rose */ { RGB( 3, 1, 6), RGB(11, 6,16), RGB(23,16,29), RGB(31,29,31), RGB(21,17,25), RGB(31,12,22), RGB( 9, 4,14), RGB(15, 9,21), RGB(25,19,30) },
    /* Corvari   slate + coral */ { RGB( 2, 2, 3), RGB(10,10,13), RGB(22,22,27), RGB(30,30,31), RGB(20,20,24), RGB(31,14,10), RGB( 8, 8,11), RGB(14,14,18), RGB(24,24,28) }
};

static palette_color_t bg_pal[8 * 4];
static uint8_t base_race;               /* the theme a screen starts with (the player's race; Terran on menus) */

static void build_palettes(uint8_t race)
{
    const Theme *t = &themes[race < 6 ? race : 0];
    uint8_t i;
    for (i = 0; i < 6; i++) { bg_pal[i * 4] = t->bg; bg_pal[i * 4 + 1] = t->line; bg_pal[i * 4 + 2] = t->light; }
    bg_pal[0 * 4 + 3] = t->ink;
    bg_pal[1 * 4 + 3] = t->dim;
    bg_pal[2 * 4 + 3] = RGB( 6,28, 8);
    bg_pal[3 * 4 + 3] = RGB( 8,20,31);
    bg_pal[4 * 4 + 3] = RGB(31, 8, 6);
    bg_pal[5 * 4 + 3] = t->accent;
    bg_pal[6 * 4 + 0] = t->light; bg_pal[6 * 4 + 1] = t->bg; bg_pal[6 * 4 + 2] = t->bg; bg_pal[6 * 4 + 3] = t->bg;
    bg_pal[7 * 4 + 0] = t->head0; bg_pal[7 * 4 + 1] = t->head1; bg_pal[7 * 4 + 2] = t->headl; bg_pal[7 * 4 + 3] = RGB(31,31,31);
}

void theme_use(uint8_t race)
{
    if (!is_cgb) return;
    build_palettes(race);
    set_bkg_palette(0, 8, bg_pal);
}

void theme_base(uint8_t race) { base_race = race; }

static const palette_color_t spr_palettes[5 * 4] = {
    /* 0 cursor  */ RGB(0,0,0), RGB(0,0,0), RGB(0,0,0), RGB(31,27,6),
    /* 1 neutral */ RGB(0,0,0), RGB(19,19,25), RGB(19,19,25), RGB(31,31,31),
    /* 2 yours   */ RGB(0,0,0), RGB( 6,28, 8), RGB( 6,28, 8), RGB(24,31,24),
    /* 3 friend  */ RGB(0,0,0), RGB( 8,20,31), RGB( 8,20,31), RGB(24,28,31),
    /* 4 enemy   */ RGB(0,0,0), RGB(31, 8, 6), RGB(31, 8, 6), RGB(31,24,22)
};

static const uint16_t race_col[6] = {
    RGB(10, 22, 31), RGB(10, 28, 26), RGB( 8, 28,  8), RGB(27, 17,  8), RGB(31, 12, 22), RGB(31, 14, 10)
};
uint16_t race_color(uint8_t race) { return race_col[race < 6 ? race : 0]; }

void bg_flash(uint16_t c)
{
    uint8_t i;
    if (is_cgb) for (i = 0; i < 8; i++) set_bkg_palette_entry(i, 0, c);
}

void bg_flash_end(void)
{
    uint8_t i;
    if (is_cgb) for (i = 0; i < 8; i++) set_bkg_palette_entry(i, 0, bg_pal[i * 4]);
}

void pal_ink(uint8_t slot, uint16_t ink)
{
    uint8_t k;
    if (!is_cgb) return;
    for (k = 0; k < 3; k++) bg_pal[slot * 4 + k] = bg_pal[k];
    bg_pal[slot * 4 + 3] = ink;
    set_bkg_palette(slot, 1, &bg_pal[slot * 4]);
}

void spr_pal_load(uint8_t slot, const uint16_t *colors4) { if (is_cgb) set_sprite_palette(slot, 1, colors4); }
void spr_pal_reset(void) { if (is_cgb) set_sprite_palette(0, 5, spr_palettes); }

void gfx_init(void)
{
    is_cgb = (_cpu == CGB_TYPE);

    if (is_cgb) {
        build_palettes(base_race);
        set_bkg_palette(0, 8, bg_pal);
        set_sprite_palette(0, 5, spr_palettes);
    } else {
        /* original Game Boy: color 0 = black ... color 3 = white */
        BGP_REG = 0x1B;
        OBP0_REG = 0x1B;
        OBP1_REG = 0x1B;
    }

    font_init();
    font_color(3, 0);
    font_load(font_ibm);                 /* lands on tiles 0..95 */

    set_bkg_data(T_HLINE, UI_TILE_COUNT, ui_tiles);
    set_sprite_data(0, SPR_TILES, cursor_tile);
    set_sprite_tile(0, 0);
}

/* ---- Low level helpers -------------------------------------------------- */

static void attr_row(uint8_t x, uint8_t y, uint8_t w, uint8_t pal)
{
    uint8_t buf[32];
    uint8_t i;
    for (i = 0; i < w; i++) buf[i] = pal;
    VBK_REG = 1;
    set_bkg_tiles(x, y, w, 1, buf);
    VBK_REG = 0;
}

void set_pal(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t pal)
{
    uint8_t r;
    if (!is_cgb) return;
    for (r = 0; r < h; r++) attr_row(x, y + r, w, pal);
}

void pal_load(uint8_t slot, const uint16_t *colors4)
{
    if (is_cgb) set_bkg_palette(slot, 1, colors4);
}

void put_tile(uint8_t x, uint8_t y, uint8_t tile, uint8_t pal)
{
    set_bkg_tile_xy(x, y, tile);
    if (is_cgb) {
        VBK_REG = 1;
        set_bkg_tile_xy(x, y, pal);
        VBK_REG = 0;
    }
}

void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t tile, uint8_t pal)
{
    uint8_t buf[32];
    uint8_t i, r;
    for (i = 0; i < w; i++) buf[i] = tile;
    for (r = 0; r < h; r++) set_bkg_tiles(x, y + r, w, 1, buf);
    set_pal(x, y, w, h, pal);
}

void screen_reset(void)
{
    uint8_t row[32];
    uint8_t i, y;

    for (i = 0; i < 32; i++) row[i] = T_BLANK;
    for (y = 0; y < 32; y++) set_bkg_tiles(0, y, 32, 1, row);
    if (is_cgb) {
        VBK_REG = 1;
        for (y = 0; y < 32; y++) set_bkg_tiles(0, y, 32, 1, row);   /* attrs = 0 (pal 0) */
        VBK_REG = 0;
    }
    if (is_cgb) { build_palettes(base_race); set_bkg_palette(0, 8, bg_pal); }   /* undo per-screen palette overrides */
    move_bkg(0, 0);
    HIDE_WIN;
    for (i = 0; i < 40; i++) hide_sprite(i);       /* cursor + ship markers */
    SHOW_BKG;
    SHOW_SPRITES;
}

/* ---- Text --------------------------------------------------------------- */

static uint8_t glyph(char c)
{
    if (c >= 'a' && c <= 'z') c -= 32;          /* we only draw capitals */
    if ((uint8_t)c < 32 || (uint8_t)c > 127) return T_BLANK;
    return (uint8_t)(c - 32);
}

void text(uint8_t x, uint8_t y, const char *s, uint8_t pal)
{
    uint8_t buf[SCREEN_W];
    uint8_t n = 0;
    while (*s && n < SCREEN_W - x) buf[n++] = glyph(*s++);
    if (!n) return;
    set_bkg_tiles(x, y, n, 1, buf);
    set_pal(x, y, n, 1, pal);
}

void text_w(uint8_t x, uint8_t y, const char *s, uint8_t w, uint8_t pal)
{
    uint8_t buf[SCREEN_W];
    uint8_t n = 0;
    while (*s && n < w) buf[n++] = glyph(*s++);
    while (n < w) buf[n++] = T_BLANK;
    set_bkg_tiles(x, y, w, 1, buf);
    set_pal(x, y, w, 1, pal);
}

void text_rw(uint8_t x, uint8_t y, const char *s, uint8_t w, uint8_t pal)
{
    uint8_t buf[SCREEN_W];
    uint8_t len = (uint8_t)strlen(s);
    uint8_t pad, n;
    if (len > w) len = w;
    pad = w - len;
    for (n = 0; n < pad; n++) buf[n] = T_BLANK;
    for (n = 0; n < len; n++) buf[pad + n] = glyph(s[n]);
    set_bkg_tiles(x, y, w, 1, buf);
    set_pal(x, y, w, 1, pal);
}

/* ---- Lines, bars, header/footer ----------------------------------------- */

void hline(uint8_t x, uint8_t y, uint8_t w)
{
    fill(x, y, w, 1, T_HLINE, PAL_UI);
}

void vline(uint8_t x, uint8_t y, uint8_t h)
{
    fill(x, y, 1, h, T_VLINE, PAL_UI);
}

const uint8_t sl_pal[5] = { PAL_RED, PAL_BLUE, PAL_GOLD, PAL_GREEN, PAL_UI };

void bar(uint8_t x, uint8_t y, uint8_t w, uint8_t pct, uint8_t pal)
{
    uint8_t buf[8];
    uint8_t t;
    uint16_t filled, start;
    if (w > 8) w = 8;
    if (pct > 100) pct = 100;
    filled = ((uint16_t)pct * w * 8) / 100;
    for (t = 0; t < w; t++) {
        uint8_t k;
        start = (uint16_t)t * 8;
        if (filled <= start) k = 0;
        else if (filled - start >= 8) k = 8;
        else k = (uint8_t)(filled - start);
        buf[t] = T_BAR0 + k;
    }
    set_bkg_tiles(x, y, w, 1, buf);
    set_pal(x, y, w, 1, pal);
}

void header_turn(uint16_t turn)
{
    char b[12];
    if (!turn) return;
    if (turn >= 1000) {                              /* "TURN 1234" would crowd the title: use "T1234" */
        b[0] = 'T';
        fmt_u(b + 1, turn);
    } else {
        b[0] = 'T'; b[1] = 'U'; b[2] = 'R'; b[3] = 'N'; b[4] = ' ';
        fmt_u(b + 5, turn);
    }
    fill((uint8_t)(SCREEN_W - 9), 0, 9, 1, T_BLANK, PAL_HEAD);
    text_rw(SCREEN_W - 9, 0, b, 9, PAL_HEAD);
}

void header(const char *title, uint16_t turn)
{
    fill(0, 0, SCREEN_W, 1, T_BLANK, PAL_HEAD);
    text(1, 0, title, PAL_HEAD);
    header_turn(turn);
}

void footer(const char *s)
{
    fill(0, SCREEN_H - 1, SCREEN_W, 1, T_BLANK, PAL_HEAD);
    text((uint8_t)(strlen(s) > SCREEN_W - 1 ? 0 : 1), SCREEN_H - 1, s, PAL_HEAD);     /* a 20-character message uses the whole row */
}

/* End-turn progress: "PROCESSING" and a bar that fills as each stage of the turn completes. */
void turn_progress(void)
{
    char b[24];
    uint8_t i, n = prog_total ? (uint8_t)((uint16_t)prog_n * 8 / prog_total) : 0;
    if (n > 8) n = 8;
    strcpy(b, "PROCESSING ");
    for (i = 0; i < 8; i++) b[11 + i] = (i < n) ? '>' : '.';
    b[19] = 0;
    footer(b);
}

/* ---- Window layer ------------------------------------------------------- */

void win_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t tile, uint8_t pal)
{
    uint8_t buf[32];
    uint8_t i, r;
    for (i = 0; i < w; i++) buf[i] = tile;
    for (r = 0; r < h; r++) set_win_tiles(x, y + r, w, 1, buf);
    if (is_cgb) {
        for (i = 0; i < w; i++) buf[i] = pal;
        VBK_REG = 1;
        for (r = 0; r < h; r++) set_win_tiles(x, y + r, w, 1, buf);
        VBK_REG = 0;
    }
}

void win_text(uint8_t x, uint8_t y, const char *s, uint8_t pal)
{
    uint8_t buf[SCREEN_W];
    uint8_t n = 0;
    while (*s && n < SCREEN_W - x) buf[n++] = glyph(*s++);
    if (!n) return;
    set_win_tiles(x, y, n, 1, buf);
    if (is_cgb) {
        uint8_t i;
        for (i = 0; i < n; i++) buf[i] = pal;
        VBK_REG = 1;
        set_win_tiles(x, y, n, 1, buf);
        VBK_REG = 0;
    }
}

static void win_put(uint8_t x, uint8_t y, uint8_t tile)
{
    set_win_tiles(x, y, 1, 1, &tile);
}

void win_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    win_fill(x, y, w, h, T_BLANK, PAL_UI);
    win_fill(x + 1, y, w - 2, 1, T_HLINE, PAL_UI);
    win_fill(x + 1, y + h - 1, w - 2, 1, T_HLINE, PAL_UI);
    win_fill(x, y + 1, 1, h - 2, T_VLINE, PAL_UI);
    win_fill(x + w - 1, y + 1, 1, h - 2, T_VLINE, PAL_UI);
    win_put(x, y, T_CORNER_TL);
    win_put(x + w - 1, y, T_CORNER_TR);
    win_put(x, y + h - 1, T_CORNER_BL);
    win_put(x + w - 1, y + h - 1, T_CORNER_BR);
}

void win_show(uint8_t x_tile, uint8_t y_tile)
{
    move_win((uint8_t)(x_tile * 8 + 7), (uint8_t)(y_tile * 8));
    SHOW_WIN;
}

void win_hide(void)
{
    HIDE_WIN;
}

/* ---- Cursor sprite ------------------------------------------------------ */

void cursor_show(uint8_t tile_x, uint8_t tile_y)
{
    set_sprite_tile(0, ST_CURSOR);        /* sprite 0 is shared with the intro's stars: always restore it */
    set_sprite_prop(0, 0);
    move_sprite(0, (uint8_t)(tile_x * 8 + 8), (uint8_t)(tile_y * 8 + 16));
}

/* Ship markers use sprites 1..24: px/py = top-left screen pixel, pal = sprite palette 1..4. */
void ship_show(uint8_t slot, uint8_t px, uint8_t py, uint8_t pal, uint8_t frame)
{
    uint8_t n = (uint8_t)(slot + 1);
    set_sprite_tile(n, (uint8_t)(1 + frame));
    set_sprite_prop(n, (uint8_t)(pal & 7));
    move_sprite(n, (uint8_t)(px + 8), (uint8_t)(py + 16));
}

void ship_hide(uint8_t slot)
{
    hide_sprite((uint8_t)(slot + 1));
}

/* Free-form sprite: n = OAM slot (1..39), px/py = top-left screen pixel. */
void spr_put(uint8_t n, uint8_t px, uint8_t py, uint8_t tile, uint8_t prop)
{
    set_sprite_tile(n, tile);
    set_sprite_prop(n, prop);
    move_sprite(n, (uint8_t)(px + 8), (uint8_t)(py + 16));
}

void spr_hide(uint8_t n)
{
    hide_sprite(n);
}

void cursor_hide(void)
{
    hide_sprite(0);
}

/* ---- Big logo letters: logo_build() lives in logo.c (banked); drawing stays here so string literals stay reachable ---- */
static const char LOGO_CHARS[] = "ORINGB";

void logo_draw(uint8_t x, uint8_t y, const char *s, uint8_t pal)
{
    uint8_t k;
    uint8_t buf[2];
    for (; *s; s++, x += 2) {
        for (k = 0; k < 6 && LOGO_CHARS[k] != *s; k++) {}
        if (k == 6) continue;                       /* space or unsupported: leave blank */
        buf[0] = (uint8_t)(T_LOGO + k * 4);     buf[1] = (uint8_t)(T_LOGO + k * 4 + 1);
        set_bkg_tiles(x, y, 2, 1, buf);
        buf[0] = (uint8_t)(T_LOGO + k * 4 + 2); buf[1] = (uint8_t)(T_LOGO + k * 4 + 3);
        set_bkg_tiles(x, y + 1, 2, 1, buf);
        set_pal(x, y, 2, 2, pal);
    }
}


/* ---- Number formatting (avoids pulling in printf) ------------------------ */

char *fmt_u(char *d, uint16_t v)
{
    char t[6];
    uint8_t n = 0;
    do {
        t[n++] = (char)('0' + (v % 10));
        v /= 10;
    } while (v);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}

char *fmt_tenths(char *d, uint16_t v)
{
    d = fmt_u(d, v / 10);
    *d++ = '.';
    *d++ = (char)('0' + (v % 10));
    *d = 0;
    return d;
}
