/* Software mixer (D-SND-6). See vrx_sound_mix.h. */

#include "audio/vrx_sound_mix.h"

#include <string.h>

#define MASTER 16384 /* one voice at full level is a quarter of the range */

void vrx_mixer_init(vrx_mixer *m)
{
    memset(m, 0, sizeof *m);
}

/* 16.16 gain of an attenuation in 0.375 dB steps: 2^(-atten / 16). */
static int32_t gain_of(int atten)
{
    static const uint16_t frac[16] = { 65535, 62757, 60097, 57549, 55109,
                                       52773, 50535, 48393, 46341, 44376,
                                       42495, 40693, 38968, 37316, 35734,
                                       34219 };

    return atten >= VRX_SOUND_SILENT ? 0 : frac[atten & 15] >> (atten >> 4);
}

/* The speed the SCSP would play: 10 bits below the octave. */
static uint32_t scsp_speed(uint32_t inc)
{
    uint16_t r = vrx_sound_scsp_pitch(inc);
    int oct = ((r >> 11) ^ 8) - 8;
    uint32_t one = 0x10000u + ((uint32_t)(r & 0x3FFu) << 6);

    return oct < 0 ? one >> -oct : one << oct;
}

void vrx_mixer_run(vrx_mixer *m, const vrx_voice voices[VRX_VOICE_COUNT],
                   int16_t *out, int frames)
{
    int k, i;

    for (i = 0; i < frames; i += 64) {
        int32_t sum[64][2] = { { 0, 0 } };
        int n = frames - i < 64 ? frames - i : 64, j;

        for (k = 0; k < VRX_VOICE_COUNT; k++) {
            const vrx_voice *v = &voices[k];
            vrx_mix_voice *mv = &m->voice[k];
            const vrx_sound_sample *s;
            const int8_t *data;
            int32_t left, right;
            uint32_t speed;

            if (v->sample >= VRX_SFX_COUNT) {
                continue;
            }
            s = &vrx_sound_samples[v->sample];
            data = vrx_sound_bank + s->offset;
            left = gain_of(v->atten >= VRX_SOUND_SILENT
                               ? VRX_SOUND_SILENT
                               : v->atten + (v->pan > 0 ? v->pan * 8 : 0));
            right = gain_of(v->atten >= VRX_SOUND_SILENT
                                ? VRX_SOUND_SILENT
                                : v->atten + (v->pan < 0 ? -v->pan * 8 : 0));
            if (mv->start != v->start) {
                mv->start = v->start;
                mv->pos = mv->whole = 0;
                mv->left = left;
                mv->right = right;
            }
            speed = scsp_speed(v->inc);
            for (j = 0; j < n; j++) {
                int32_t a, b, x;

                while (mv->whole >= s->lea) {
                    mv->whole -= (uint32_t)(s->lea - s->lsa);
                }
                a = data[mv->whole];
                b = data[mv->whole + 1 < s->lea ? mv->whole + 1 : s->lsa];
                x = a * 256 + (((b - a) * (int32_t)(mv->pos >> 8)));
                mv->left += (left - mv->left) >> 8;
                mv->right += (right - mv->right) >> 8;
                sum[j][0] += (int32_t)(((int64_t)x * mv->left) >> 16);
                sum[j][1] += (int32_t)(((int64_t)x * mv->right) >> 16);
                mv->pos += speed;
                mv->whole += mv->pos >> 16;
                mv->pos &= 0xFFFFu;
            }
        }
        for (j = 0; j < n; j++) {
            for (k = 0; k < 2; k++) {
                int32_t x = (int32_t)(((int64_t)sum[j][k] * MASTER) >> 15);

                out[2 * (i + j) + k] =
                    (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
            }
        }
    }
}
