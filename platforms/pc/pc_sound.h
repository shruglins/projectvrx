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

/* A second set of voices mixed with the first, for the second player
 * (D-TWO-3); NULL = none again. */
void pc_sound_update_second(const vrx_sound *sound);

/* The music of a race (D-CRR-12): song 0 or 1 from its beginning, round and
 * round until the stop. The songs are the MP3s in music/ beside the game, decoded in
 * the background after pc_sound_init; one that is not ready yet starts when it
 * is, a missing one is silent. */
#define PC_SONGS 2
void pc_music_play(int song);
void pc_music_stop(void);

/* Before pc_render_shutdown. */
void pc_sound_shutdown(void);

#endif /* VRX_PLATFORMS_PC_PC_SOUND_H */
