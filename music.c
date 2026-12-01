#include <gb/gb.h>
#include <string.h>
#include "music.h"
#include "music_data.h"

/* Tiny 4-channel tracker, driven from the vblank interrupt (lives in ROM bank 0).
 * Channel 0/1 = pulse, 2 = wave (bass), 3 = noise (drums). Song data: music_data.h. */

static const Song *song;
static uint8_t playing, enabled = 1, cur_track = 0xFF;
static uint8_t frames, once;
static uint8_t opos[4], left[4];
static const uint8_t *ptr[4];

/* drum ids 1..5: kick, snare, closed hat, open hat, rumble */
static const uint8_t drum_env[6]  = { 0x00, 0xA1, 0x92, 0x41, 0x62, 0x73 };
static const uint8_t drum_poly[6] = { 0x00, 0x63, 0x33, 0x10, 0x10, 0x75 };

static void note_on(uint8_t ch, uint8_t n)
{
    uint16_t x;
    switch (ch) {
    case 0:
        if (!n) { NR12_REG = 0; return; }
        x = pitch_tab[n - 1];
        NR11_REG = (uint8_t)(song->duty1 << 6);
        NR12_REG = song->env1;
        NR13_REG = (uint8_t)(x & 0xFF);
        NR14_REG = (uint8_t)(0x80 | (x >> 8));
        break;
    case 1:
        if (!n) { NR22_REG = 0; return; }
        x = pitch_tab[n - 1];
        NR21_REG = (uint8_t)(song->duty2 << 6);
        NR22_REG = song->env2;
        NR23_REG = (uint8_t)(x & 0xFF);
        NR24_REG = (uint8_t)(0x80 | (x >> 8));
        break;
    case 2:
        if (!n) { NR30_REG = 0; return; }
        x = pitch_tab[n - 1];
        NR30_REG = 0x80;
        NR31_REG = 0;
        NR32_REG = song->vol3;
        NR33_REG = (uint8_t)(x & 0xFF);
        NR34_REG = (uint8_t)(0x80 | (x >> 8));
        break;
    default:
        if (!n || n > 5) { NR42_REG = 0; return; }
        NR41_REG = 0;
        NR42_REG = drum_env[n];
        NR43_REG = drum_poly[n];
        NR44_REG = 0x80;
        break;
    }
}

static void next_event(uint8_t ch)
{
    uint8_t n;
    for (;;) {
        n = *ptr[ch]++;
        if (n == 0xFF) {                                   /* end of phrase: next one in the order list */
            opos[ch]++;
            if (song->ord[ch][opos[ch]] == 0xFF) {
                if (once) { playing = 0; NR12_REG = 0; NR22_REG = 0; NR30_REG = 0; NR42_REG = 0; return; }   /* jingles end */
                opos[ch] = 0;                                    /* loop the song */
            }
            ptr[ch] = song->phr[ch][song->ord[ch][opos[ch]]];
            continue;
        }
        left[ch] = *ptr[ch]++;
        note_on(ch, n);
        return;
    }
}

/* ---- Sound effects ---- */
static uint8_t sfx_enabled = 1, seq_left;
static const uint8_t *seq_ptr;
static const uint8_t seq_win[]  = { 37, 6, 41, 6, 44, 6, 49, 30, 0xFF };
static const uint8_t seq_lose[] = { 32, 9, 29, 9, 25, 9, 20, 36, 0xFF };

static void seq_note(void)
{
    uint8_t n = *seq_ptr++;
    uint16_t x;
    if (n == 0xFF) { seq_ptr = 0; NR12_REG = 0; return; }
    seq_left = *seq_ptr++;
    x = pitch_tab[n - 1];
    NR10_REG = 0;
    NR11_REG = 0x80;
    NR12_REG = 0xA3;
    NR13_REG = (uint8_t)(x & 0xFF);
    NR14_REG = (uint8_t)(0x80 | (x >> 8));
}

void sfx_enable(uint8_t on) { sfx_enabled = on; }

void sfx(uint8_t id)
{
    if (!sfx_enabled) return;
    switch (id) {
    case SFX_LASER:                          /* falling zap */
        NR10_REG = 0x1A; NR11_REG = 0x80; NR12_REG = 0xE2; NR13_REG = 0xBE; NR14_REG = 0x87;
        break;
    case SFX_BOOM:                           /* low rumble burst */
        NR41_REG = 0; NR42_REG = 0xF5; NR43_REG = 0x72; NR44_REG = 0x80;
        break;
    case SFX_HIT:                            /* short crack */
        NR41_REG = 0; NR42_REG = 0xC2; NR43_REG = 0x33; NR44_REG = 0x80;
        break;
    case SFX_ROUND:                          /* blip */
        NR10_REG = 0; NR11_REG = 0x40; NR12_REG = 0x91; NR13_REG = 0x00; NR14_REG = 0x86;
        break;
    case SFX_WIN:  seq_ptr = seq_win;  seq_left = 1; break;
    case SFX_LOSE: seq_ptr = seq_lose; seq_left = 1; break;
    }
}

static void music_isr(void)
{
    uint8_t ch;
    if (seq_ptr && --seq_left == 0) seq_note();
    if (!playing) return;
    if (++frames < song->speed) return;
    frames = 0;
    for (ch = 0; ch < 4; ch++) {
        if (--left[ch] == 0) next_event(ch);
        if (!playing) break;
    }
}

static void silence(void)
{
    NR12_REG = 0; NR22_REG = 0; NR30_REG = 0; NR42_REG = 0;
}

static void start_track(uint8_t track)
{
    uint8_t ch, i;
    volatile uint8_t *wram = (volatile uint8_t *)0xFF30;
    playing = 0;
    cur_track = track;
    once = (uint8_t)(track >= TRK_FANFARE);
    song = &songs[track];
    silence();
    for (i = 0; i < 16; i++) wram[i] = song->wave[i];      /* wave RAM, channel 3's DAC is off */
    for (ch = 0; ch < 4; ch++) {
        opos[ch] = 0;
        ptr[ch] = song->phr[ch][song->ord[ch][0]];
        left[ch] = 1;
    }
    frames = (uint8_t)(song->speed - 1);                    /* first tick on the next vblank */
    if (enabled) playing = 1;
}

void music_init(void)
{
    NR52_REG = 0x80;       /* sound on */
    NR50_REG = 0x77;       /* both speakers, full volume */
    NR51_REG = 0xFF;       /* every channel to both speakers */
    add_VBL(music_isr);
}

void music_play(uint8_t track)
{
    if (track >= sizeof songs / sizeof songs[0]) return;
    if (track == cur_track && (playing || !enabled)) return;
    start_track(track);
}

void music_enable(uint8_t on)
{
    enabled = on;
    if (!on) {
        playing = 0;
        silence();
    } else if (cur_track != 0xFF) {
        start_track(cur_track);
    }
}

void music_duck(uint8_t on)
{
    if (on) { playing = 0; seq_ptr = 0; silence(); }
}
