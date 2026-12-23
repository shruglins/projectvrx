/* SDL2 sound output (D-SND-6) and the music (D-CRR-12). See pc_sound.h. */

#ifdef _WIN32

#include "pc_sound.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL2/SDL.h>

#include "audio/vrx_sound_mix.h"
#include "pc_song.h"

#define BLOCK_FRAMES 512 /* 12 ms */

static SDL_AudioDeviceID g_device;
static vrx_mixer g_mixer;                    /* callback only */
static vrx_voice g_voices[VRX_VOICE_COUNT];  /* under the device lock */

/* The second player's (pc_sound_update_second). */
static vrx_mixer g_mixer_2;
static vrx_voice g_voices_2[VRX_VOICE_COUNT];
static int g_second;

/* Music under the effects: half level, as on the Saturn, and 50 ms up or
 * down so that it does not click. */
#define MUSIC_LEVEL 16384 /* of 32768 */
#define MUSIC_STEP  8

typedef struct song {
    int16_t *samples;
    size_t frames; /* 0 = not there (yet) */
} song;

static const char *const g_song_file[PC_SONGS] = {
    "music/cliff-road-charge.mp3", "music/midnight-headland.mp3"
};
static song g_songs[PC_SONGS];  /* under the device lock, like the rest */
static int g_song = -1;         /* the one asked for, -1 = none */
static int g_song_now = -1;     /* the one playing */
static size_t g_song_at;
static int g_song_level;
static SDL_Thread *g_song_thread;
static SDL_atomic_t g_song_quit;

static int16_t clip(int v)
{
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

static void music_mix(int16_t *out, int frames)
{
    for (; frames > 0; frames--, out += 2) {
        const song *s;

        if (g_song_now != g_song && g_song_level == 0) {
            g_song_now = g_song;
            g_song_at = 0;
        }
        if (g_song_now < 0 || g_songs[g_song_now].frames == 0) {
            g_song_level = 0;
            if (g_song_now == g_song) {
                return;
            }
            continue;
        }
        s = &g_songs[g_song_now];
        if (g_song_now != g_song) {
            g_song_level -= MUSIC_STEP;
        } else if (g_song_level < MUSIC_LEVEL) {
            g_song_level += MUSIC_STEP;
        }
        out[0] = clip(out[0] + s->samples[g_song_at * 2] * g_song_level /
                                   32768);
        out[1] = clip(out[1] + s->samples[g_song_at * 2 + 1] * g_song_level /
                                   32768);
        g_song_at = g_song_at + 1 < s->frames ? g_song_at + 1 : 0;
    }
}

static void fill(void *user, Uint8 *stream, int bytes)
{
    int16_t *out = (int16_t *)(void *)stream;

    (void)user;
    vrx_mixer_run(&g_mixer, g_voices, out, bytes / 4);
    if (g_second && bytes / 4 <= BLOCK_FRAMES) {
        static int16_t more[BLOCK_FRAMES * 2];
        int i;

        vrx_mixer_run(&g_mixer_2, g_voices_2, more, bytes / 4);
        for (i = 0; i < bytes / 2; i++) {
            out[i] = clip(out[i] + more[i]);
        }
    }
    music_mix(out, bytes / 4);
}

static int SDLCALL load_songs(void *user)
{
    char *base = SDL_GetBasePath();
    int i;

    (void)user;
    for (i = 0; i < PC_SONGS && !SDL_AtomicGet(&g_song_quit); i++) {
        char path[1024];
        song s;

        snprintf(path, sizeof path, "%s%s", base != NULL ? base : "",
                 g_song_file[i]);
        s.frames = pc_song_decode(path, &s.samples);
        if (s.frames == 0) {
            fprintf(stderr, "music: cannot play %s\n", g_song_file[i]);
            continue;
        }
        printf("music: %s, %d s\n", g_song_file[i],
               (int)(s.frames / PC_SONG_HZ));
        SDL_LockAudioDevice(g_device);
        g_songs[i] = s;
        SDL_UnlockAudioDevice(g_device);
    }
    SDL_free(base);
    return 0;
}

void pc_music_play(int number)
{
    if (g_device == 0) {
        return;
    }
    SDL_LockAudioDevice(g_device);
    g_song = number;
    SDL_UnlockAudioDevice(g_device);
}

void pc_music_stop(void)
{
    pc_music_play(-1);
}

int pc_sound_init(void)
{
    SDL_AudioSpec want;
    int i;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "pc_sound: %s; running silent\n", SDL_GetError());
        return -1;
    }
    memset(&want, 0, sizeof want);
    want.freq = VRX_SOUND_MIX_HZ;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = BLOCK_FRAMES;
    want.callback = fill;
    vrx_mixer_init(&g_mixer);
    for (i = 0; i < VRX_VOICE_COUNT; i++) {
        g_voices[i].sample = VRX_SOUND_NONE;
    }
    /* No changes allowed: SDL converts to what the device wants. */
    g_device = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (g_device == 0) {
        fprintf(stderr, "pc_sound: %s; running silent\n", SDL_GetError());
        return -1;
    }
    SDL_PauseAudioDevice(g_device, 0);
    printf("sound: %d Hz, %d voices\n", VRX_SOUND_MIX_HZ, VRX_VOICE_COUNT);
    if (VRX_SOUND_MIX_HZ == PC_SONG_HZ) {
        g_song_thread = SDL_CreateThread(load_songs, "songs", NULL);
    }
    return 0;
}

void pc_sound_update(const vrx_sound *sound)
{
    if (g_device == 0) {
        return;
    }
    SDL_LockAudioDevice(g_device);
    memcpy(g_voices, sound->voice, sizeof g_voices);
    SDL_UnlockAudioDevice(g_device);
}

void pc_sound_update_second(const vrx_sound *sound)
{
    if (g_device == 0) {
        return;
    }
    SDL_LockAudioDevice(g_device);
    if (sound == NULL) {
        g_second = 0;
    } else {
        if (!g_second) {
            vrx_mixer_init(&g_mixer_2);
            g_second = 1;
        }
        memcpy(g_voices_2, sound->voice, sizeof g_voices_2);
    }
    SDL_UnlockAudioDevice(g_device);
}

void pc_sound_shutdown(void)
{
    int i;

    SDL_AtomicSet(&g_song_quit, 1);
    SDL_WaitThread(g_song_thread, NULL);
    g_song_thread = NULL;
    if (g_device != 0) {
        SDL_CloseAudioDevice(g_device);
        g_device = 0;
    }
    for (i = 0; i < PC_SONGS; i++) {
        free(g_songs[i].samples);
        g_songs[i].samples = NULL;
        g_songs[i].frames = 0;
    }
}

#endif /* _WIN32 */
