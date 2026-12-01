#ifndef MUSIC_H
#define MUSIC_H

#include <stdint.h>

/* Track ids: 0 = overworld, 1..4 = race themes (race id + 1), 5 = council vote. */
#define TRK_OVERWORLD 0
#define TRK_COUNCIL   7
#define TRK_FANFARE   8       /* victory: plays once */
#define TRK_DIRGE     9       /* defeat: plays once */
#define TRK_RACE(r)   ((uint8_t)((r) + 1))

void music_init(void);              /* start the sound hardware and the vblank player */
void music_play(uint8_t track);     /* no restart if that track is already playing */
void music_enable(uint8_t on);      /* options toggle */
void music_duck(uint8_t on);        /* 1 = silence the tune (battle scenes); the next music_play brings it back */

/* Sound effects (battle scenes). They use the pulse-1 and noise channels, so the tune is ducked while they play. */
enum { SFX_LASER, SFX_BOOM, SFX_HIT, SFX_ROUND, SFX_WIN, SFX_LOSE };
void sfx_enable(uint8_t on);        /* options toggle */
void sfx(uint8_t id);

#endif
