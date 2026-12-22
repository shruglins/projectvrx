#ifndef VRX_PLATFORMS_PC_PC_SONG_H
#define VRX_PLATFORMS_PC_PC_SONG_H

/* A song file (MP3) to samples, with the decoder Windows brings along
 * (Media Foundation; D-CRR-12). The game and tools/song_tracks.c use it.
 * _WIN32 only. */

#include <stddef.h>
#include <stdint.h>

#define PC_SONG_HZ 44100 /* stereo, 16 bit */

/* All of the file at `path` (UTF-8). Returns the number of frames (left and
 * right sample) and *samples to free(), or 0 when Windows cannot decode it.
 * Blocks for part of a second; from any thread. */
size_t pc_song_decode(const char *path, int16_t **samples);

#endif /* VRX_PLATFORMS_PC_PC_SONG_H */
