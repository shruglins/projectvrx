#ifndef VRX_SAT_SOUND_H
#define VRX_SAT_SOUND_H

/* Sound on the Saturn (D-SND-8): the first SH-2 writes the SCSP's slots
 * itself. The 68000 stays off, so there is no sound program to build. */

#include <stdint.h>

#include "audio/vrx_sound.h"

/* What loading the samples did, for the runner. */
typedef struct sat_sound_load {
    uint32_t bytes;  /* of VRX_SOUND_BANK_BYTES; fewer: the game is silent */
    uint32_t errors; /* sound RAM words that did not read back as written */
    uint32_t ms;     /* all tries */
    int tries;
} sat_sound_load;

/* 68000 off, all slots quiet, samples from the disc's SOUND.BIN to sound RAM
 * (once, at boot, D-SND-9). If that fails the volume stays 0 and the game
 * runs silent. Needs sat_time_init. */
void sat_sound_init(void);

/* Voices to slots; only what changed is written. Once per picture, on the
 * first CPU, with no VDP transfer running. */
void sat_sound_update(const vrx_sound *sound);

/* The second player's sounds (D-SFT-4), beside the first's; without the
 * rain, which is the same for both. */
void sat_sound_update_second(const vrx_sound *sound);

/* The music of a race: song 0 or 1, tracks 2 and 3 of the disc, over and over
 * until the stop (D-CRR-12). A disc without them is silent. */
#define SAT_SONGS 2
void sat_music_play(int song);
void sat_music_stop(void);

const sat_sound_load *sat_sound_loaded(void);

/* Over the samples as they are in sound RAM now: rotate left by one, add the
 * next 16-bit word. Slow (reads all of it). */
uint32_t sat_sound_checksum(void);

/* For the runner: the sample position of a slot, in 4096-sample steps, and
 * its envelope level, as the SCSP reports them (it is playing when the
 * envelope is not 0x1F). */
uint16_t sat_sound_monitor(int slot);

/* Key-ons so far. */
uint32_t sat_sound_starts(void);

#endif /* VRX_SAT_SOUND_H */
