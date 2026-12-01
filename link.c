#pragma bank 255
#include <gb/gb.h>
#include <string.h>
#include "game.h"

/*
 * Link cable layer (v1.4).  Two Game Boys, one the HOST (drives the serial clock) and one the GUEST.
 * Everything is polled, with interrupts off during a transfer, so it also works in an emulator that
 * links two instances over a network.  See MULTIPLAYER.md.
 *
 * Both sides always swap one 64-byte block at a time (full duplex):
 *   [0] 0xA5 sync   [1] seq (fragment index I send, 0xFF = nothing)   [2] ack (fragments I accepted)
 *   [3] nfrag (fragments in my message)   [4] n (payload bytes)   [5..61] payload   [62..63] checksum
 * A message of any size (up to ~14 KB) is cut into 57-byte fragments, acknowledged and re-sent on error.
 */

#define BLK   64
#define PAY   57
#define SYNC  0xA5

uint8_t link_role;                    /* LINK_NONE / LINK_HOST / LINK_GUEST */
uint8_t link_fast;                    /* 1 = 262 kHz serial clock (Game Boy Color pairs only) */
uint8_t link_patience = 60;
uint16_t link_blocks, link_errors;    /* statistics for the test screen */

#define EXTRA 2                       /* bytes past the block: the reply may lag by up to EXTRA bytes */
static uint8_t tx[BLK + EXTRA], rx[BLK + EXTRA];

static uint16_t chk(const uint8_t *p)
{
    uint16_t s = 0x6B1D;
    uint8_t i;
    for (i = 0; i < BLK - 2; i++) { s = (uint16_t)((s << 1) | (s >> 15)); s ^= p[i]; s += 0x0033; }
    return s;
}

static uint16_t chk(const uint8_t *p);

/*
 * Transfers are waited for with the serial interrupt (and halt), never by polling SC/SB: reading the
 * serial registers in the middle of a transfer upsets some emulators (and gains nothing on hardware).
 * The VBL interrupt stays on, and sys_time gives a timeout.
 */
static volatile uint8_t sio_flag;
static void sio_isr(void) NONBANKED { sio_flag = 1; }

static uint8_t xwait(uint8_t frames)               /* 1 = transfer finished, 0 = timed out */
{
    uint16_t t0 = sys_time;
    while (!sio_flag) {
        __asm__("halt\n nop");
        if ((uint16_t)(sys_time - t0) >= frames) return 0;
    }
    sio_flag = 0;
    return 1;
}

static uint8_t resync = 1;      /* set after a failure: host leaves a long gap, guest waits for it */

/*
 * One 64-byte full-duplex swap (plus EXTRA bytes, see below).  Returns 0 if the other side did not
 * clock in time (guest only).  The reply byte that reaches the host can lag the clock when the guest
 * is slow to reload, so the host clocks EXTRA more bytes and looks for the offset at which the reply
 * block checks out.
 */
static uint8_t swap_block(void)
{
    uint8_t i, o, g;
    uint16_t t;
    uint8_t ctl = (uint8_t)(link_fast ? 0x02 : 0x00);
    uint16_t c;

    if (link_role == LINK_HOST) {
        ctl |= 0x01;
        if (resync) { for (i = 0; i < 3; i++) wait_vbl_done(); }
        for (i = 0; i < BLK + EXTRA; i++) {
            SB_REG = tx[i];
            sio_flag = 0;
            SC_REG = (uint8_t)(0x80 | ctl);
            if (!xwait(4)) return 0;
            rx[i] = SB_REG;
            for (t = 0; t < 150; t++) __asm__("nop");       /* gap: the guest needs time to reload */
        }
        for (o = 0; o <= EXTRA; o++) {                     /* find where the reply block starts */
            c = chk(rx + o);
            if (rx[o] == SYNC && rx[o + BLK - 2] == (uint8_t)(c & 0xFF) && rx[o + BLK - 1] == (uint8_t)(c >> 8)) break;
        }
        if (o && o <= EXTRA) for (i = 0; i < BLK; i++) rx[i] = rx[i + o];
    } else {
        sio_flag = 0;
        SB_REG = tx[0];
        SC_REG = (uint8_t)(0x80 | ctl);
        if (resync) {                                      /* skip a block already under way: wait for idle */
            while (xwait(2)) { sio_flag = 0; SB_REG = tx[0]; SC_REG = (uint8_t)(0x80 | ctl); }
            g = 20;
        } else g = 20;
        for (i = 0; i < BLK + EXTRA; i++) {
            if (!xwait(i ? 3 : g)) return 0;
            rx[i] = SB_REG;
            if (i + 1 < BLK + EXTRA) { SB_REG = tx[i + 1]; SC_REG = (uint8_t)(0x80 | ctl); }
        }
    }
    link_blocks++;
    return 1;
}

static uint8_t rx_ok(void)
{
    uint16_t c = chk(rx);
    return (uint8_t)(rx[0] == SYNC && rx[BLK - 2] == (uint8_t)(c & 0xFF) && rx[BLK - 1] == (uint8_t)(c >> 8));
}

static void tx_build(uint8_t seq, uint8_t ack, uint8_t nfrag, const uint8_t *p, uint8_t n)
{
    uint16_t c;
    memset(tx, 0, BLK + EXTRA);
    tx[0] = SYNC; tx[1] = seq; tx[2] = ack; tx[3] = nfrag; tx[4] = n;
    if (n) memcpy(tx + 5, p, n);
    c = chk(tx);
    tx[BLK - 2] = (uint8_t)(c & 0xFF);
    tx[BLK - 1] = (uint8_t)(c >> 8);
}

/* Cancel key: B held. */
static uint8_t cancelled(void)
{
    return (uint8_t)((joypad() & J_B) != 0);
}

/* Find each other.  HOST sends hellos until a guest answers; GUEST listens.  Returns 1 when connected. */
uint8_t link_connect(uint8_t role) BANKED
{
    uint8_t good = 0, miss = 0;
    link_role = role;
    add_SIO(sio_isr);
    set_interrupts((uint8_t)(IE_REG | SIO_IFLAG));
    link_blocks = link_errors = 0;
    while (good < 4) {
        tx_build(0xF0, 0, 0, 0, 0);                                  /* 0xF0 = hello */
        if (swap_block() && rx_ok() && rx[1] == 0xF0) { good++; miss = 0; resync = 0; }
        else {
            resync = 1;
            good = 0;
            if (++miss == 0) miss = 1;
            if (cancelled()) { link_role = LINK_NONE; return 0; }
            if (role == LINK_HOST) { uint8_t k; for (k = 0; k < 4; k++) wait_vbl_done(); }
        }
    }
    return 1;
}

/*
 * Swap one message each way.  Both sides call this at the same time (out may be empty, in may receive
 * up to inmax bytes).  Returns 1 on success, 0 if the link was lost.
 */
uint8_t link_swap(const uint8_t *out, uint16_t outlen, uint8_t *in, uint16_t inmax, uint16_t *inlen) BANKED
{
    uint8_t nfrag = (uint8_t)((outlen + PAY - 1) / PAY);
    uint8_t t = 0, r = 0, peer_n = 0xFF, peer_ack = 0, bad = 0, seq, n, ra;
    uint16_t off;
    uint16_t got = 0;

    for (;;) {
        seq = (t < nfrag) ? t : 0xFF;
        off = (uint16_t)t * PAY;
        n = 0;
        if (t < nfrag) { n = (uint8_t)((outlen - off) > PAY ? PAY : (outlen - off)); }
        ra = r;                                                       /* what my block tells the peer I hold */
        tx_build(seq, r, nfrag, out + off, n);
        if (!swap_block() || !rx_ok()) {
            resync = 1;
            link_errors++;
            if (link_patience && ++bad > link_patience) return 0;
            if (cancelled()) return 0;
            continue;
        }
        bad = 0;
        peer_n = rx[3];
        peer_ack = rx[2];
        if (rx[1] == r && r < peer_n && rx[4] <= PAY) {               /* the fragment I was waiting for */
            if (got + rx[4] <= inmax) memcpy(in + got, rx + 5, rx[4]);
            got = (uint16_t)(got + rx[4]);
            r++;
        }
        if (peer_ack > t) t = peer_ack;
        /* done when, in this one swap, I showed I hold everything and the peer showed the same: both sides
           see the same four facts, so both stop after the same swap */
        if (ra >= peer_n && peer_ack >= nfrag) { *inlen = got; return 1; }
    }
}
