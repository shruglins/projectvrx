#ifndef VRX_PLATFORMS_PC_PC_SOUND_H
#define VRX_PLATFORMS_PC_PC_SOUND_H

/* SDL2 sound output (D-SND-6): plays the voices of vrx_sound.h through the
 * software mixer. _WIN32 only, like pc_render.h. */

#include "audio/vrx_sound.h"

/* After pc_render_init. Returns 0, or -1 without a sound device: the game
 * then runs silent and the calls below do nothing. */
int pc_sound_init(void);

/* The voices from now on; copied. */
void pc_sound_update(const vrx_sound *sound);

/* Before pc_render_shutdown. */
void pc_sound_shutdown(void);

#endif /* VRX_PLATFORMS_PC_PC_SOUND_H */
