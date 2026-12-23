#include "test_harness.h"

#include <string.h>

#include "audio/vrx_sound.h"
#include "audio/vrx_sound_mix.h"
#include "core/vrx_determinism.h"
#include "world/vrx_circuits.h"

/* Sound tests (suite 22, D-SND-6): the table fits the data, the race and the
 * menu start the right samples, and listening does not change the race. */

static vrx_race g_race;
static vrx_sound g_sound;

VRX_TEST(sound_bank_table)
{
    int i;

    for (i = 0; i < VRX_SFX_COUNT; i++) {
        const vrx_sound_sample *s = &vrx_sound_samples[i];
        uint32_t next = i + 1 < VRX_SFX_COUNT ? vrx_sound_samples[i + 1].offset
                                              : VRX_SOUND_BANK_BYTES;

        VRX_ASSERT(s->offset % 4 == 0 && s->lsa < s->lea);
        VRX_ASSERT(s->offset + s->lea < next);
        /* Loops repeat their start after the end; one-shots end in silence. */
        VRX_ASSERT(vrx_sound_bank[s->offset + s->lea] ==
                   vrx_sound_bank[s->offset + s->lsa]);
    }
    VRX_ASSERT(VRX_SOUND_BANK_BYTES < 512u * 1024u);
}

VRX_TEST(sound_scsp_pitch)
{
    VRX_ASSERT(vrx_sound_scsp_pitch(0x10000u) == 0x0000);
    VRX_ASSERT(vrx_sound_scsp_pitch(0x8000u) == 0x7800);
    VRX_ASSERT(vrx_sound_scsp_pitch(0x4000u) == 0x7000);
    VRX_ASSERT(vrx_sound_scsp_pitch(0x18000u) == 0x0200);
    VRX_ASSERT(vrx_sound_scsp_pitch(0x20000u) == 0x0800);
}

/* The six-car start, two ticks per update as on the Saturn. */
VRX_TEST(sound_race_start)
{
    uint8_t before = 0;
    int beeps = 0, go = 0, silent = 0, t;
    int16_t out[2 * 735];
    vrx_mixer mixer;
    long loud = 0;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_race_start(&g_race, 6, 5, 3);
    vrx_sound_init(&g_sound);
    vrx_mixer_init(&mixer);
    for (t = 0; t < (int)VRX_DETERMINISM_RACE_TICKS; t++) {
        vrx_sim_input in;
        int i, heard = 0;

        vrx_determinism_drive(&g_race.player, &in);
        vrx_race_step(&g_race, &in);
        if (t % 2 == 0) {
            continue;
        }
        vrx_sound_race(&g_sound, &g_race);
        if (g_sound.voice[VRX_VOICE_RACE].start != before) {
            before = g_sound.voice[VRX_VOICE_RACE].start;
            beeps += g_sound.voice[VRX_VOICE_RACE].sample ==
                     VRX_SFX_COUNT_BEEP;
            go += g_sound.voice[VRX_VOICE_RACE].sample == VRX_SFX_COUNT_GO;
        }
        for (i = 0; i < 5; i++) {
            heard += g_sound.voice[i].atten < 60;
        }
        silent += heard == 0;
        vrx_mixer_run(&mixer, g_sound.voice, out, 735);
        for (i = 0; i < 2 * 735; i++) {
            loud += out[i] == 32767 || out[i] == -32768;
        }
    }
    VRX_ASSERT(beeps == 3 && go == 1);
    VRX_CHECK(silent == 0, "the engine is always heard");
    VRX_CHECK(loud == 0, "the mix does not clip");
    VRX_CHECK(vrx_race_hash(&g_race) == vrx_determinism_race_hash,
              "the race is the same with sound");
}

/* An opponent coming closer sounds higher than one going away, and on its
 * own side. */
VRX_TEST(sound_doppler)
{
    const vrx_voice *v = &g_sound.voice[VRX_VOICE_OPPONENT];
    uint32_t still = 0, closer = 0, away = 0;
    int k;

    for (k = 0; k < 3; k++) {
        vrx_vehicle_state *o = &g_race.opponent[0].body;

        vrx_race_init(&g_race, 2);
        vrx_sound_init(&g_sound);
        o->position[0] = 20 * 65536; /* to the right, yaw 0 */
        o->velocity[0] = k == 0 ? 0 : k == 1 ? -10 * 65536 : 10 * 65536;
        vrx_sound_race(&g_sound, &g_race);
        if (k == 0) {
            still = v->inc;
        } else if (k == 1) {
            closer = v->inc;
        } else {
            away = v->inc;
        }
        VRX_ASSERT(v->pan == 4 && v->atten < VRX_SOUND_SILENT);
    }
    VRX_ASSERT(closer > away && still > 0);
}

VRX_TEST(sound_menu)
{
    vrx_menu m;
    vrx_menu_input in;

    memset(&in, 0, sizeof in);
    vrx_menu_init(&m, 0, 0);
    vrx_sound_init(&g_sound);
    in.confirm = 1;
    vrx_menu_update(&m, &in);
    vrx_sound_menu(&g_sound, &m, VRX_MENU_MAIN, 0, &in);
    VRX_ASSERT(g_sound.voice[VRX_VOICE_MENU].sample == VRX_SFX_MENU_SELECT);
    in.confirm = 0;
    in.back = 1;
    vrx_menu_update(&m, &in);
    vrx_sound_menu(&g_sound, &m, VRX_MENU_CAR, 0, &in);
    VRX_ASSERT(g_sound.voice[VRX_VOICE_MENU].sample == VRX_SFX_MENU_BACK);
    in.back = 0;
    in.down = 1;
    vrx_menu_update(&m, &in);
    vrx_sound_menu(&g_sound, &m, VRX_MENU_MAIN, 0, &in);
    VRX_ASSERT(g_sound.voice[VRX_VOICE_MENU].sample == VRX_SFX_MENU_LOCKED);
}

/* D-RAIN-7: heard in rain only, louder in heavy rain, and it never starts
 * again while it runs. */
VRX_TEST(sound_rain)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    const vrx_voice *v = &g_sound.voice[VRX_VOICE_RAIN];
    int w, i, level[VRX_WEATHER_COUNT];

    for (w = 0; w < VRX_WEATHER_COUNT; w++) {
        vrx_weather_set(w);
        vrx_circuit_load(VRX_CIRCUIT_TEST);
        vrx_race_start(&g_race, 6, 5, 3);
        vrx_sound_init(&g_sound);
        for (i = 0; i < 60; i++) {
            vrx_race_step(&g_race, &in);
            vrx_sound_race(&g_sound, &g_race);
        }
        level[w] = v->atten;
        VRX_ASSERT(w == VRX_WEATHER_DRY
                       ? v->sample == VRX_SOUND_NONE
                       : v->sample == VRX_SFX_RAIN && v->start == 1);
    }
    VRX_ASSERT(level[0] == VRX_SOUND_SILENT && level[2] < level[1] &&
               level[1] < VRX_SOUND_SILENT);
    vrx_weather_set(VRX_WEATHER_DRY);
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

const vrx_test_case vrx_sound_tests[] = {
    { "sound: sample table", sound_bank_table },
    { "sound: SCSP pitch", sound_scsp_pitch },
    { "sound: race start", sound_race_start },
    { "sound: Doppler and side", sound_doppler },
    { "sound: menu", sound_menu },
    { "sound: rain", sound_rain },
};
const int vrx_sound_count =
    (int)(sizeof vrx_sound_tests / sizeof vrx_sound_tests[0]);
