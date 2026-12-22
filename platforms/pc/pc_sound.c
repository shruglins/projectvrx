/* SDL2 sound output (D-SND-6). See pc_sound.h. */

#ifdef _WIN32

#include "pc_sound.h"

#include <stdio.h>
#include <string.h>

#include <SDL2/SDL.h>

#include "audio/vrx_sound_mix.h"

#define BLOCK_FRAMES 512 /* 12 ms */

static SDL_AudioDeviceID g_device;
static vrx_mixer g_mixer;                    /* callback only */
static vrx_voice g_voices[VRX_VOICE_COUNT];  /* under the device lock */

static void fill(void *user, Uint8 *stream, int bytes)
{
    (void)user;
    vrx_mixer_run(&g_mixer, g_voices, (int16_t *)(void *)stream, bytes / 4);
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

void pc_sound_shutdown(void)
{
    if (g_device != 0) {
        SDL_CloseAudioDevice(g_device);
        g_device = 0;
    }
}

#endif /* _WIN32 */
