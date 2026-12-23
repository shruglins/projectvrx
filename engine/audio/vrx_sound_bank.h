#ifndef VRX_AUDIO_VRX_SOUND_BANK_H
#define VRX_AUDIO_VRX_SOUND_BANK_H

/* Written by tools/gen_sfx.py; do not edit. */

/* The Saturn samples (signed 8-bit mono), one after the other. Both
 * platforms play these (D-SND-6). */

#include <stdint.h>

typedef enum vrx_sfx {
    VRX_SFX_ENG_SALOON_IDLE,
    VRX_SFX_ENG_SALOON_LOW,
    VRX_SFX_ENG_SALOON_MID,
    VRX_SFX_ENG_SALOON_HIGH,
    VRX_SFX_ENG_SALOON_LIMIT,
    VRX_SFX_ENG_SALOON_SHIFT,
    VRX_SFX_OPP_SALOON,
    VRX_SFX_ENG_BUGGY_IDLE,
    VRX_SFX_ENG_BUGGY_LOW,
    VRX_SFX_ENG_BUGGY_MID,
    VRX_SFX_ENG_BUGGY_HIGH,
    VRX_SFX_ENG_BUGGY_LIMIT,
    VRX_SFX_ENG_BUGGY_SHIFT,
    VRX_SFX_OPP_BUGGY,
    VRX_SFX_SKID_ASPHALT,
    VRX_SFX_SKID_MUD,
    VRX_SFX_SKID_GRAVEL,
    VRX_SFX_ROLL_GRASS,
    VRX_SFX_ROLL_DIRT,
    VRX_SFX_MUD_SPLASH,
    VRX_SFX_HIT_CAR_LIGHT,
    VRX_SFX_HIT_CAR_HEAVY,
    VRX_SFX_HIT_WALL_LIGHT,
    VRX_SFX_HIT_WALL_HEAVY,
    VRX_SFX_LAND_SOFT,
    VRX_SFX_LAND_HARD,
    VRX_SFX_BOTTOM_OUT,
    VRX_SFX_COUNT_BEEP,
    VRX_SFX_COUNT_GO,
    VRX_SFX_FINISH_JINGLE,
    VRX_SFX_BEST_LAP,
    VRX_SFX_MENU_MOVE,
    VRX_SFX_MENU_SELECT,
    VRX_SFX_MENU_BACK,
    VRX_SFX_MENU_LOCKED,
    VRX_SFX_RAIN,
    VRX_SFX_COUNT
} vrx_sfx;

typedef struct vrx_sound_sample {
    uint32_t offset;   /* bytes into the bank, a multiple of 4 */
    uint16_t lsa, lea; /* loop start and end (samples; end not played). A
                        * one-shot loops on its silent last samples */
    uint32_t inc;      /* natural speed, 0x10000 = 44100 Hz */
    uint32_t rpm_k;    /* engines: speed = (sound rpm * rpm_k) >> 12 */
    uint8_t atten;     /* mix level, SCSP steps of 0.375 dB */
} vrx_sound_sample;

#define VRX_SOUND_BANK_BYTES 328292u

extern const vrx_sound_sample vrx_sound_samples[VRX_SFX_COUNT];
extern const int8_t vrx_sound_bank[]; /* vrx_sound_data.c */

#endif
