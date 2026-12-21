/* Sound on the Saturn (D-SND-8). See sat_sound.h. Voice i is slot i. */

#include "sat_sound.h"

#include <yaul.h>

#include "sat_time.h"

/* Cache-through addresses. 16-bit accesses only: the SCSP is behind a
 * 16-bit bus. */
#define SOUND_RAM   ((volatile uint16_t *)0x25A00000)
#define SLOT(i)     ((volatile uint16_t *)(0x25B00000 + (i) * 0x20))
#define SCSP_COMMON ((volatile uint16_t *)0x25B00400)
#define SLOTS       32

/* Slot registers, as 16-bit indices. */
enum { R_KEY, R_SA, R_LSA, R_LEA, R_EG1, R_EG2, R_TL, R_MOD, R_PITCH, R_LFO,
       R_DSP, R_OUT, R_COUNT = 16 };

#define KEY_EXECUTE 0x1000u /* all slots take their KEY_ON bit now */
#define KEY_ON      0x0800u
#define KEY_LOOP    0x0020u /* normal loop */
#define KEY_PCM8    0x0010u
#define TL_NO_STACK 0x0200u /* leave the FM sound stack alone */

/* After key off, before key on again: two samples (46 us), so that the
 * SCSP has seen the slot off. */
#define KEY_OFF_COUNTS 50u

static struct {
    uint8_t started;
    bool playing;
    uint16_t key, tl, pitch, out;
} g_slot[VRX_VOICE_COUNT];
static uint32_t g_errors, g_starts;

void sat_sound_init(void)
{
    const uint16_t *data = (const uint16_t *)(const void *)vrx_sound_bank;
    uint32_t i;
    int k;

    smpc_smc_sndoff_call();
    SCSP_COMMON[0] = 0x0200; /* 512 KB of sound RAM, master volume 0 */
    for (i = 0; i < SLOTS; i++) {
        for (k = 0; k < R_COUNT; k++) {
            SLOT(i)[k] = 0;
        }
        SLOT(i)[R_EG2] = 0x001F; /* fastest release */
    }
    SLOT(0)[R_KEY] = KEY_EXECUTE; /* everything the BIOS played: off */

    for (i = 0; i < VRX_SOUND_BANK_BYTES / 2; i++) {
        SOUND_RAM[i] = data[i];
    }
    g_errors = 0;
    for (i = 0; i < VRX_SOUND_BANK_BYTES / 2; i += 61) {
        g_errors += SOUND_RAM[i] != data[i];
    }
    for (i = 0; i < VRX_VOICE_COUNT; i++) {
        g_slot[i].playing = false;
        g_slot[i].key = 0;
    }
    g_starts = 0;
    SCSP_COMMON[0] = 0x020F; /* full master volume */
}

static uint16_t tl_of(const vrx_voice *v)
{
    return (uint16_t)(TL_NO_STACK | v->atten);
}

static uint16_t out_of(const vrx_voice *v)
{
    /* Bit 4 quietens the right side instead of the left; 3 dB a step. */
    unsigned pan = v->pan < 0 ? 0x10u | (unsigned)-v->pan : (unsigned)v->pan;

    return (uint16_t)(0xE000u | pan << 8);
}

static void changed(volatile uint16_t *reg, uint16_t *was, uint16_t now)
{
    if (*was != now) {
        *was = now;
        *reg = now;
    }
}

void sat_sound_update(const vrx_sound *sound)
{
    uint32_t start = 0; /* voices to start, one bit each */
    bool off = false;
    uint16_t since;
    int i;

    for (i = 0; i < VRX_VOICE_COUNT; i++) {
        const vrx_voice *v = &sound->voice[i];

        if (v->sample >= VRX_SFX_COUNT ||
            (g_slot[i].playing && g_slot[i].started == v->start)) {
            continue;
        }
        start |= 1u << i;
        if (g_slot[i].playing) {
            g_slot[i].key = (uint16_t)(g_slot[i].key & ~KEY_ON);
            SLOT(i)[R_KEY] = g_slot[i].key;
            off = true;
        }
    }
    if (off) {
        SLOT(0)[R_KEY] = (uint16_t)(g_slot[0].key | KEY_EXECUTE);
        since = sat_time_now();
        while (sat_time_since(since) < KEY_OFF_COUNTS) {
        }
    }
    for (i = 0; i < VRX_VOICE_COUNT; i++) {
        const vrx_voice *v = &sound->voice[i];
        volatile uint16_t *slot = SLOT(i);

        if (start & (1u << i)) {
            const vrx_sound_sample *s = &vrx_sound_samples[v->sample];

            g_slot[i].key = (uint16_t)(KEY_ON | KEY_LOOP | KEY_PCM8 |
                                       (s->offset >> 16));
            g_slot[i].tl = tl_of(v);
            g_slot[i].pitch = vrx_sound_scsp_pitch(v->inc);
            g_slot[i].out = out_of(v);
            g_slot[i].started = v->start;
            g_slot[i].playing = true;
            slot[R_SA] = (uint16_t)s->offset;
            slot[R_LSA] = s->lsa;
            slot[R_LEA] = s->lea;
            slot[R_EG1] = 0x001F; /* full level at once, held */
            slot[R_EG2] = 0x3C1F; /* no key scaling, fastest release */
            slot[R_TL] = g_slot[i].tl;
            slot[R_PITCH] = g_slot[i].pitch;
            slot[R_OUT] = g_slot[i].out;
            slot[R_KEY] = g_slot[i].key;
            g_starts++;
        } else if (g_slot[i].playing) {
            changed(&slot[R_TL], &g_slot[i].tl, tl_of(v));
            changed(&slot[R_PITCH], &g_slot[i].pitch,
                    vrx_sound_scsp_pitch(v->inc));
            changed(&slot[R_OUT], &g_slot[i].out, out_of(v));
        }
    }
    if (start != 0) {
        SLOT(0)[R_KEY] = (uint16_t)(g_slot[0].key | KEY_EXECUTE);
    }
}

uint32_t sat_sound_errors(void)
{
    return g_errors;
}

uint32_t sat_sound_starts(void)
{
    return g_starts;
}

uint16_t sat_sound_monitor(int slot)
{
    uint16_t since;

    SCSP_COMMON[4] = (uint16_t)(slot << 11); /* MSLC */
    since = sat_time_now();
    while (sat_time_since(since) < KEY_OFF_COUNTS) {
    }
    return SCSP_COMMON[4]; /* CA in bits 7..10; SGC, EG in 0..6 */
}
