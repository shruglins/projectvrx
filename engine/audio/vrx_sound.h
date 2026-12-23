#ifndef VRX_AUDIO_VRX_SOUND_H
#define VRX_AUDIO_VRX_SOUND_H

/* What is heard and how (D-SND-6): reads the race, writes a small set of
 * voices. A backend only turns voices into sound: the Saturn into SCSP
 * slots (platforms/saturn/sat_sound.c), the PC into a mix (vrx_sound_mix.c).
 *
 * Reads the race and never writes it, so the simulation is the same with
 * and without sound. Call it once per picture: events are found by comparing
 * with the update before, so skipped ticks lose nothing that matters.
 * Integers only, no heap, no I/O. */

#include <stdint.h>

#include "ai/vrx_race.h"
#include "audio/vrx_sound_bank.h"
#include "graphics/vrx_menu.h"
#include "graphics/vrx_pause.h"

enum {
    VRX_VOICE_ENGINE = 0,  /* 4 loops by rpm */
    VRX_VOICE_LIMITER = 4,
    VRX_VOICE_OPPONENT = 5, /* the two nearest */
    VRX_VOICE_SKID = 7,
    VRX_VOICE_ROLL,        /* grass, dirt, mud splash */
    VRX_VOICE_HIT,
    VRX_VOICE_BODY,        /* landing, bottoming out */
    VRX_VOICE_SHIFT,
    VRX_VOICE_RACE,        /* countdown, finish, best lap */
    VRX_VOICE_MENU,
    VRX_VOICE_RAIN,        /* D-RAIN-7 */
    VRX_VOICE_COUNT        /* under 16: SCSP slots 16 and 17 set the CD level */
};
#define VRX_VOICE_OPPONENTS 2

#define VRX_SOUND_SILENT 255 /* atten */
#define VRX_SOUND_NONE   255 /* sample */

typedef struct vrx_voice {
    uint8_t sample; /* vrx_sfx or VRX_SOUND_NONE */
    uint8_t start;  /* changes when the sample starts from its beginning */
    uint8_t atten;  /* 0.375 dB steps, 255 = silent */
    int8_t pan;     /* -4 left .. 4 right, 3 dB less on the other side each */
    uint32_t inc;   /* speed, 0x10000 = 44100 samples a second */
} vrx_voice;

typedef struct vrx_sound {
    vrx_voice voice[VRX_VOICE_COUNT];
    /* The update before. */
    uint8_t valid;
    uint8_t phase, countdown, limiter, airborne;
    uint8_t gear;
    uint32_t tick, best_ticks;
    fx32 velocity[3];
    uint16_t air_ticks, duck, hit_wait, bottom_wait;
    uint8_t throttle_atten;
    uint8_t opp_gear[VRX_RACE_MAX_CARS];
    int8_t opp_car[VRX_VOICE_OPPONENTS]; /* car of the voice, 0 = none */
} vrx_sound;

void vrx_sound_init(vrx_sound *s);

/* The race as it is now. */
void vrx_sound_race(vrx_sound *s, const vrx_race *race);

/* After vrx_menu_update: screen and cursor before it, and its input. */
void vrx_sound_menu(vrx_sound *s, const vrx_menu *menu, int screen_before,
                    int cursor_before, const vrx_menu_input *input);

/* After vrx_pause_update: the cursor before it and what it returned. Call
 * vrx_sound_silence when the pause menu opens. */
void vrx_sound_pause(vrx_sound *s, const vrx_pause *pause, int cursor_before,
                     int picked);

/* Everything off, at once (pages without a game). */
void vrx_sound_silence(vrx_sound *s);

/* SCSP pitch register, OCT and FNS, of a speed (not 0). */
uint16_t vrx_sound_scsp_pitch(uint32_t inc);

#endif /* VRX_AUDIO_VRX_SOUND_H */
