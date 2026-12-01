#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "gfx.h"

/* Link play screen: choose HOST or JOIN, connect, then run a self test of the cable. */

static uint8_t sel;
static const char *const items[3] = { "HOST A GAME", "JOIN A GAME", "SPEED:" };

static void draw_menu(void)
{
    uint8_t i;
    for (i = 0; i < 3; i++) {
        uint8_t y = (uint8_t)(5 + i * 2);
        uint8_t pal = (i == sel) ? PAL_HILITE : PAL_UI;
        fill(0, y, SCREEN_W, 1, T_BLANK, pal);
        if (i == sel) put_tile(0, y, '>' - 32, pal);
        text(2, y, items[i], pal);
    }
    text(9, 9, link_fast ? "FAST  " : "NORMAL", sel == 2 ? PAL_HILITE : PAL_GOLD);
}

void link_screen_enter(void) BANKED
{
    sel = 0; mp_pending = 0;
    link_role = LINK_NONE;
    header("LINK PLAY", 0);
    text(1, 2, "TWO BOYS, ONE CABLE", PAL_DIM);
    draw_menu();
    text(1, 12, "FAST NEEDS TWO GBC AND", PAL_DIM);
    text(1, 13, "BOTH SIDES THE SAME.", PAL_DIM);
    footer("+:CHOOSE A:GO B:BACK");
}

uint8_t mp_on, mp_peer = 0xFF, mp_pending;
Design mp_des[NUM_SHIPS];
Persp gp;
HOffer ho_out, ho_in;
uint8_t ho_reply;
static HOffer pend_h, pend_g, gout;           /* offers waiting for the host / the guest to answer; the guest's new offer */
static uint8_t greply;
uint8_t mp_turns;                                  /* completed link turns (test hook) */
static uint8_t mbuf[sizeof(Design) * NUM_SHIPS];   /* one order record at a time */

static void status(const char *a, const char *b, uint8_t pal)
{
    fill(0, 4, SCREEN_W, 11, T_BLANK, PAL_UI);
    text(1, 6, a, pal);
    if (b) text(1, 8, b, PAL_DIM);
    footer("B:CANCEL");
}

/* The galaxy is on the wire and the other side has it: start playing. */
static void begin(void)
{
    mp_on = 1;
    play_reset();
}

uint8_t mp_taken, mp_second;      /* races already picked (bitmask) / 1 = I pick second (I lost the dice) */

static void frame(const char *a, const char *b, uint8_t pal)
{
    theme_use(RACE_TERRAN);
    header("LINK PLAY", 0);
    status(a, b, pal);
}

static uint8_t sw(const uint8_t *o, uint16_t ol, uint8_t *i, uint16_t im);

static void pause(uint8_t frames) { while (frames--) wait_vbl_done(); }

/* 1d20 each, highest wins, ties roll again.  Both sides run this at the same time. */
static uint8_t dice(void)
{
    uint8_t mine, theirs, k;
    char b[24];
    for (;;) {
        for (k = 0; k < 12; k++) {                    /* a short tumble */
            fmt_u(b, (uint8_t)(1 + (sys_time + k * 7 + DIV_REG) % 20));
            text_w(8, 8, b, 4, PAL_DIM);
            pause(4);
        }
        mine = (uint8_t)(1 + ((uint8_t)(sys_time ^ DIV_REG) + (link_role == LINK_HOST ? 3 : 11) * 5u) % 20);
        if (!sw(&mine, 1, &theirs, 1)) return 2;
        strcpy(b, "YOU ROLL "); fmt_u(b + 9, mine);
        text_w(1, 7, b, 18, PAL_GOLD);
        strcpy(b, "THEY ROLL "); fmt_u(b + 10, theirs);
        text_w(1, 9, b, 18, PAL_GOLD);
        text_w(1, 11, mine == theirs ? "TIE: ROLL AGAIN" : (mine > theirs ? "YOU PICK A RACE FIRST" : "THEY PICK FIRST"), 19, mine == theirs ? PAL_RED : PAL_GREEN);
        pause(90);
        if (mine != theirs) return (uint8_t)(mine > theirs);
    }
}

/* Connect, roll for the first pick, and (when I lost) wait for the winner's pick.  Returns the next screen. */
uint8_t mp_begin(uint8_t role) BANKED
{
    uint8_t d, race;
    uint16_t got = 0;

    mp_on = 0; mp_peer = 0xFF; mp_taken = 0; mp_second = 0;
    if (role == LINK_HOST) frame("WAITING FOR GUEST...", "ON THE OTHER GAME BOY:", PAL_GOLD), text(1, 9, "LINK PLAY, JOIN A GAME", PAL_DIM);
    else frame("WAITING FOR HOST...", "HOST: LINK PLAY, HOST", PAL_GOLD);
    if (!link_connect(role)) return SCR_LINK;
    fill(0, 4, SCREEN_W, 11, T_BLANK, PAL_UI);
    text(1, 5, "ROLL FOR FIRST PICK", PAL_UI);
    link_patience = 0;
    d = dice();
    if (d == 2) { link_patience = 60; link_role = LINK_NONE; return SCR_LINK; }
    if (d) { mp_pending = 1; link_patience = 60; return SCR_RACE; }
    frame("OTHER PLAYER PICKS", "A RACE FIRST...", PAL_GOLD);
    if (!link_swap(0, 0, &race, 1, &got) || got != 1 || race >= NUM_RACES) { link_patience = 60; link_role = LINK_NONE; return SCR_LINK; }
    link_patience = 60;
    mp_peer = race; mp_taken = (uint8_t)(1 << race); mp_second = 1; mp_pending = 1;
    return SCR_RACE;
}

/* A race has been chosen on the race screen.  Returns the next screen. */
uint8_t mp_pick_done(uint8_t race) BANKED
{
    uint8_t other;
    uint16_t got = 0;

    ng.race = race;
    link_patience = 0;
    if (!sw(&race, 1, 0, 0)) goto fail;
    if (!mp_second) {                                  /* I picked first: now the other player picks */
        frame("OTHER PLAYER PICKS", "THEIR RACE...", PAL_GOLD);
        if (!link_swap(0, 0, &other, 1, &got) || got != 1 || other >= NUM_RACES || other == race) goto fail;
        mp_peer = other;
    }
    link_patience = 60;
    if (link_role == LINK_HOST) return SCR_MAP;       /* the host sets up the galaxy */
    return mp_guest_wait();
fail:
    link_patience = 60; link_role = LINK_NONE; mp_pending = 0;
    return SCR_LINK;
}

/* Host: the setup is done, deal the galaxy.  1 = started. */
uint8_t mp_host_start(void) BANKED
{
    uint8_t hdr[2];
    uint16_t got;

    frame("DEALING THE GALAXY...", 0, PAL_GOLD);
    link_patience = 0;
    game_new(ng.race);
    memset(&gp, 0, sizeof gp);                          /* the guest starts out knowing nobody, like the host */
    for (hdr[0] = 0; hdr[0] < NUM_RACES; hdr[0]++) { gp.rel[hdr[0]] = REL_NEUTRAL; gp.att[hdr[0]] = g.races[hdr[0]].attitude; }
    gp.enc_kind = ENC_NONE;
    hdr[0] = mp_peer; hdr[1] = ng.race;
    if (!link_swap(hdr, 2, hdr, 0, &got) || !link_swap((const uint8_t *)&g, sizeof g, hdr, 0, &got)) {
        link_patience = 60; status("LINK LOST", 0, PAL_RED); mp_peer = 0xFF; link_role = LINK_NONE; return 0;
    }
    link_patience = 60;
    begin();
    return 1;
}

/* Guest: wait while the host sets up, then receive the galaxy.  Returns the next screen. */
uint8_t mp_guest_wait(void) BANKED
{
    uint8_t hdr[2];
    uint16_t got = 0;

    frame("HOST IS SETTING UP", "THE GALAXY...", PAL_GOLD);
    link_patience = 0;
    if (!link_swap(hdr, 0, hdr, 2, &got) || got != 2 || hdr[0] >= NUM_RACES) goto fail;
    status("RECEIVING GALAXY...", 0, PAL_GOLD);
    if (!link_swap(hdr, 0, (uint8_t *)&g, sizeof g, &got) || got != sizeof g) goto fail;
    link_patience = 60;
    /* the host's Game arrives with the host as the player: turn it around */
    mp_peer = g.player;
    g.player = hdr[0];
    design_set_defaults();
    memset(&ord, 0, sizeof ord);
    ev_text[0] = 0;
    fx_refresh();
    map_build();
    g.sel = map_home(1);
    begin();
    return SCR_GALAXY;
fail:
    link_patience = 60; link_role = LINK_NONE; mp_pending = 0;
    return SCR_LINK;
}

uint8_t link_screen_update(uint8_t keys, uint8_t pressed) BANKED
{
    uint8_t old = sel;
    (void)keys;
    if (pressed & J_B) return SCR_TITLE;
    if (pressed & J_UP)   sel = (uint8_t)(sel ? sel - 1 : 2);
    if (pressed & J_DOWN) sel = (uint8_t)(sel < 2 ? sel + 1 : 0);
    if (sel == 2 && (pressed & (J_LEFT | J_RIGHT | J_A))) { link_fast ^= 1; old = 99; }
    if (sel != old) draw_menu();
    if ((pressed & (J_A | J_START)) && sel < 2) {
        return mp_begin(sel == 0 ? LINK_HOST : LINK_GUEST);
    }
    return SCR_STAY;
}

/* ---- End of turn in a link game ---------------------------------------------------------------------
 * Guest: sends what it may have changed (its planets, fleets, treasury/research, designs), then waits for the
 * host to deal the new Game.  Host: collects them into its copy, runs the turn, deals the Game.
 * Every swap has the same shape on both sides; the side with nothing to say sends an empty message. */

static uint8_t sw(const uint8_t *o, uint16_t ol, uint8_t *i, uint16_t im)
{
    uint16_t got;
    return link_swap(o, ol, i, im, &got);
}

static void lost(void)
{
    mp_on = 0; link_role = LINK_NONE;
    strcpy(ev_text, "LINK LOST");
}

static void swap_des(void)
{
    uint8_t i, j;
    uint8_t *a = (uint8_t *)g.pdes, *b = (uint8_t *)mp_des;
    for (j = 0; j < sizeof g.pdes; j++) { i = a[j]; a[j] = b[j]; b[j] = i; }
}

void persp_swap(void) BANKED
{
    uint8_t i, t;
    uint16_t w;
    Stats st;
    for (i = 0; i < NUM_RACES; i++) {
        t = g.races[i].rel; g.races[i].rel = gp.rel[i]; gp.rel[i] = t;
        t = g.races[i].attitude; g.races[i].attitude = gp.att[i]; gp.att[i] = t;
        t = g.races[i].enc_cd; g.races[i].enc_cd = gp.cd[i]; gp.cd[i] = t;
    }
    t = g.met; g.met = gp.met; gp.met = t;
    t = g.enc_race; g.enc_race = gp.enc_race; gp.enc_race = t;
    t = g.enc_kind; g.enc_kind = gp.enc_kind; gp.enc_kind = t;
    t = g.enc_a; g.enc_a = gp.enc_a; gp.enc_a = t;
    t = g.enc_b; g.enc_b = gp.enc_b; gp.enc_b = t;
    w = g.enc_c; g.enc_c = gp.enc_c; gp.enc_c = w;
    st = g.stats; g.stats = gp.stats; gp.stats = st;
}

/* The turn from the guest's point of view: roles and diplomacy swapped, the same code runs again. */
static void guest_pass(void)
{
    uint8_t t;
    gp.rel[g.player] = g.races[mp_peer].rel;               /* the two humans' relation is kept in the host's view */
    persp_swap();
    t = g.player; g.player = mp_peer; mp_peer = t;
    fx_refresh();
    diplo_drift();
    enc_update();
    t = g.player; g.player = mp_peer; mp_peer = t;
    persp_swap();
    fx_refresh();
}

/* ---- Offers between the humans (host side) ---------------------------------------------------------- */

static void ho_tell(uint8_t to_guest, uint8_t code)       /* a notice for the proposer */
{
    if (to_guest) { if (gp.enc_kind != ENC_NONE) return; gp.enc_kind = ENC_HNOTE; gp.enc_race = g.player; gp.enc_a = code; }
    else          { if (g.enc_kind != ENC_NONE) return;  g.enc_kind = ENC_HNOTE;  g.enc_race = mp_peer;  g.enc_a = code; }
}

static uint8_t ho_deliver(uint8_t to_guest, const HOffer *o)   /* 1 = delivered */
{
    uint8_t k = (uint8_t)(o->kind == HO_PEACE ? ENC_HPEACE : ENC_HTRADE);
    if (to_guest) { if (gp.enc_kind != ENC_NONE) return 0; gp.enc_kind = k; gp.enc_race = g.player; pend_g = *o; }
    else          { if (g.enc_kind != ENC_NONE) return 0;  g.enc_kind = k;  g.enc_race = mp_peer;  pend_h = *o; ho_in = *o; }
    return 1;
}

/* A accepted B's... no: `to` accepted what `from` proposed.  Returns the notice for `from`. */
static uint8_t ho_apply(uint8_t from, uint8_t to, const HOffer *o)
{
    RaceState *a = &g.races[from], *b = &g.races[to];
    uint8_t i;
    if (o->kind == HO_PEACE) { g.races[mp_peer].rel = REL_PEACE; return HN_PEACE; }
    if (g.races[mp_peer].rel == REL_WAR || a->credits < o->cr) return HN_FAILED;
    if (!tech_has(to, o->ask) || tech_has(from, o->ask)) return HN_FAILED;
    for (i = 0; i < 4; i++) if (o->give[i] != 0xFF && !tech_has(from, o->give[i])) return HN_FAILED;
    tech_grant(from, o->ask);
    for (i = 0; i < 4; i++) if (o->give[i] != 0xFF) tech_grant(to, o->give[i]);
    a->credits = (uint16_t)(a->credits - o->cr);
    b->credits = (uint16_t)(b->credits + o->cr);
    if (b->credits > 9999) b->credits = 9999;
    return HN_TRADE;
}

static void ho_process(void)
{
    uint8_t n;
    /* answers to last turn's offers */
    if (pend_h.kind) {
        if (ho_reply == 1) n = ho_apply(mp_peer, g.player, &pend_h); else n = (uint8_t)(pend_h.kind == HO_PEACE ? HN_NOPEACE : HN_NOTRADE);
        ho_tell(1, n);
        pend_h.kind = HO_NONE;
    }
    if (pend_g.kind) {
        if (greply == 1) n = ho_apply(g.player, mp_peer, &pend_g); else n = (uint8_t)(pend_g.kind == HO_PEACE ? HN_NOPEACE : HN_NOTRADE);
        ho_tell(0, n);
        pend_g.kind = HO_NONE;
    }
    ho_reply = 0;
    /* new proposals */
    if (ho_out.kind == HO_WAR) { g.races[mp_peer].rel = REL_WAR; ho_tell(1, HN_WAR); }
    if (gout.kind == HO_WAR) { g.races[mp_peer].rel = REL_WAR; ho_tell(0, HN_WAR); }
    if (ho_out.kind == HO_PEACE || ho_out.kind == HO_TRADE) if (g.races[mp_peer].rel != REL_WAR || ho_out.kind == HO_PEACE) ho_deliver(1, &ho_out);
    if (gout.kind == HO_PEACE || gout.kind == HO_TRADE) if (g.races[mp_peer].rel != REL_WAR || gout.kind == HO_PEACE) ho_deliver(0, &gout);
    ho_out.kind = HO_NONE; gout.kind = HO_NONE;
}

static uint8_t send_orders(void)
{
    uint8_t i, hdr[2] = { 0, 0 };
    for (i = 0; i < NUM_SYSTEMS; i++) if (g.planets[i].owner == g.player) hdr[0]++;
    for (i = 0; i < MAX_FLEETS; i++) if (g.fleets[i].owner == g.player) hdr[1]++;
    if (!sw(hdr, 2, 0, 0)) return 0;
    for (i = 0; i < NUM_SYSTEMS; i++) {
        if (g.planets[i].owner != g.player) continue;
        mbuf[0] = i; memcpy(mbuf + 1, &g.planets[i], sizeof(Planet));
        if (!sw(mbuf, 1 + sizeof(Planet), 0, 0)) return 0;
    }
    for (i = 0; i < MAX_FLEETS; i++) {
        if (g.fleets[i].owner != g.player) continue;
        mbuf[0] = i; memcpy(mbuf + 1, &g.fleets[i], sizeof(Fleet));
        if (!sw(mbuf, 1 + sizeof(Fleet), 0, 0)) return 0;
    }
    if (!sw((const uint8_t *)&g.races[g.player], sizeof(RaceState), 0, 0)) return 0;
    {   /* what this player decided about the other races */
        Persp *p = (Persp *)mbuf;
        for (i = 0; i < NUM_RACES; i++) { p->rel[i] = g.races[i].rel; p->att[i] = g.races[i].attitude; p->cd[i] = g.races[i].enc_cd; }
        p->met = g.met; p->enc_race = g.enc_race; p->enc_kind = g.enc_kind; p->enc_a = g.enc_a; p->enc_b = g.enc_b; p->enc_c = g.enc_c;
        if (!sw(mbuf, sizeof(Persp), 0, 0)) return 0;
    }
    memcpy(mbuf, &ho_out, sizeof(HOffer)); mbuf[sizeof(HOffer)] = ho_reply;
    if (!sw(mbuf, sizeof(HOffer) + 1, 0, 0)) return 0;
    if (!sw((const uint8_t *)g.pdes, sizeof g.pdes, 0, 0)) return 0;
    ho_out.kind = HO_NONE; ho_reply = 0;
    return 1;
}

static uint8_t take_orders(void)
{
    uint8_t i, k, hdr[2], np, nf;
    uint16_t got;
    RaceState *rs = &g.races[mp_peer];
    if (!link_swap(0, 0, hdr, 2, &got) || got != 2) return 0;
    np = hdr[0]; nf = hdr[1];
    for (i = 0; i < MAX_FLEETS; i++) if (g.fleets[i].owner == mp_peer) g.fleets[i].owner = NO_OWNER;
    for (k = 0; k < np; k++) {
        if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != 1 + sizeof(Planet)) return 0;
        i = mbuf[0];
        if (i < NUM_SYSTEMS && g.planets[i].owner == mp_peer) memcpy(&g.planets[i], mbuf + 1, sizeof(Planet));
    }
    for (k = 0; k < nf; k++) {
        if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != 1 + sizeof(Fleet)) return 0;
        i = mbuf[0];
        if (i < MAX_FLEETS && g.fleets[i].owner == NO_OWNER && ((Fleet *)(mbuf + 1))->owner == mp_peer) memcpy(&g.fleets[i], mbuf + 1, sizeof(Fleet));
    }
    if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != sizeof(RaceState)) return 0;
    rs->credits = ((RaceState *)mbuf)->credits;
    rs->rcat = ((RaceState *)mbuf)->rcat;
    rs->ropt = ((RaceState *)mbuf)->ropt;
    memcpy(rs->tier, ((RaceState *)mbuf)->tier, sizeof rs->tier);        /* techs gained in diplomacy */
    memcpy(rs->own, ((RaceState *)mbuf)->own, sizeof rs->own);
    if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != sizeof(Persp)) return 0;
    {
        Persp *p = (Persp *)mbuf;
        for (i = 0; i < NUM_RACES; i++) { gp.rel[i] = p->rel[i]; gp.att[i] = p->att[i]; }
        gp.met = (uint8_t)(gp.met | p->met);
        gp.enc_race = p->enc_race; gp.enc_kind = p->enc_kind; gp.enc_a = p->enc_a; gp.enc_b = p->enc_b; gp.enc_c = p->enc_c;
    }
    if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != sizeof(HOffer) + 1) return 0;
    memcpy(&gout, mbuf, sizeof(HOffer)); greply = mbuf[sizeof(HOffer)];
    if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != sizeof g.pdes) return 0;
    memcpy(mp_des, mbuf, sizeof g.pdes);
    return 1;
}

void mp_turn(void) BANKED
{
    uint8_t me = g.player, sel = g.sel;
    uint16_t got;

    link_patience = 0;                       /* the other player may take minutes: wait */
    footer("WAITING FOR PLAYER");
    if (link_role == LINK_HOST) {
        if (!take_orders()) { link_patience = 60; lost(); return; }
        ho_process();
        footer("PROCESSING");
        game_end_turn();
        guest_pass();                        /* the AI races deal with the guest too */
        gp.rel[g.player] = g.races[mp_peer].rel;
        persp_swap();                        /* the Game goes out in the guest's point of view */
        swap_des();                          /* the guest's own designs ride in the pdes slot */
        footer("SENDING TURN");
        got = sw((const uint8_t *)&g, sizeof g, 0, 0);
        swap_des();
        persp_swap();
        if (got) got = sw((const uint8_t *)&pend_g, sizeof(HOffer), 0, 0);
        if (!got) { link_patience = 60; lost(); return; }
    } else {
        if (!send_orders()) { link_patience = 60; lost(); return; }
        if (!link_swap(0, 0, (uint8_t *)&g, sizeof g, &got) || got != sizeof g) { link_patience = 60; lost(); return; }
        g.player = me; g.sel = sel;
        if (!link_swap(0, 0, mbuf, sizeof mbuf, &got) || got != sizeof(HOffer)) { link_patience = 60; lost(); return; }
        memcpy(&ho_in, mbuf, sizeof(HOffer));
        g.council = 0;
        ev_text[0] = 0;
        fx_refresh();
    }
    link_patience = 60;
    mp_turns++;
}
