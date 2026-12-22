#ifndef VRX_AUDIO_VRX_SOUND_MIX_H
#define VRX_AUDIO_VRX_SOUND_MIX_H

/* Software mixer for the voices of vrx_sound.h: the PC's sound (D-SND-6).
 * It plays the Saturn samples with the SCSP's pitch steps, so the PC sounds
 * like the disc. No I/O. */

#include <stdint.h>

#include "audio/vrx_sound.h"

#define VRX_SOUND_MIX_HZ 44100

typedef struct vrx_mix_voice {
    uint8_t start;   /* last vrx_voice.start seen */
    uint32_t pos;    /* sample, 16.16 without the top bits of `whole` */
    uint32_t whole;
    int32_t left, right; /* gains reached, 16.16 */
} vrx_mix_voice;

typedef struct vrx_mixer {
    vrx_mix_voice voice[VRX_VOICE_COUNT];
} vrx_mixer;

void vrx_mixer_init(vrx_mixer *m);

/* `frames` stereo 16-bit samples of `voices` into out[2 * frames]. Levels
 * glide over the block. */
void vrx_mixer_run(vrx_mixer *m, const vrx_voice voices[VRX_VOICE_COUNT],
                   int16_t *out, int frames);

#endif /* VRX_AUDIO_VRX_SOUND_MIX_H */
