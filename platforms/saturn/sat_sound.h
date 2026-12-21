#ifndef VRX_SAT_SOUND_H
#define VRX_SAT_SOUND_H

/* Sound on the Saturn (D-SND-8): the first SH-2 writes the SCSP's slots
 * itself. The 68000 stays off, so there is no sound program to build. */

#include <stdint.h>

#include "audio/vrx_sound.h"

/* 68000 off, all slots quiet, samples copied to sound RAM (once, at boot).
 * Checks a few of them by reading back: see sat_sound_errors. */
void sat_sound_init(void);

/* Voices to slots; only what changed is written. Once per picture, on the
 * first CPU, with no VDP transfer running. */
void sat_sound_update(const vrx_sound *sound);

/* Sound RAM words that did not read back as written (0 = good). */
uint32_t sat_sound_errors(void);

/* For the runner: the sample position of a slot, in 4096-sample steps, and
 * its envelope level, as the SCSP reports them (it is playing when the
 * envelope is not 0x1F). */
uint16_t sat_sound_monitor(int slot);

/* Key-ons so far. */
uint32_t sat_sound_starts(void);

#endif /* VRX_SAT_SOUND_H */
