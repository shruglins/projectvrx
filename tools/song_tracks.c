/* The race songs as audio tracks of the Saturn disc (D-CRR-12): raw 44.1 kHz
 * 16-bit little-endian stereo, two seconds of silence in front (the cue
 * file's INDEX 00 to INDEX 01), whole CD sectors. Run by
 * tools/saturn_build.sh.
 *
 *   vrx_song_tracks <song.mp3> <track.raw> [<song.mp3> <track.raw> ...] */

#include <stdio.h>
#include <stdlib.h>

#include "pc_song.h"

#define SECTOR_FRAMES 588 /* 2352 bytes, 1/75 s */

static int silence(FILE *f, size_t frames)
{
    static const int16_t none[SECTOR_FRAMES * 2];

    while (frames > 0) {
        size_t n = frames < SECTOR_FRAMES ? frames : SECTOR_FRAMES;

        if (fwrite(none, 4, n, f) != n) {
            return 0;
        }
        frames -= n;
    }
    return 1;
}

int main(int argc, char **argv)
{
    int i;

    for (i = 1; i + 1 < argc; i += 2) {
        int16_t *samples;
        size_t frames = pc_song_decode(argv[i], &samples);
        size_t pad = (SECTOR_FRAMES - frames % SECTOR_FRAMES) % SECTOR_FRAMES;
        FILE *f;
        int ok;

        if (frames == 0) {
            fprintf(stderr, "song_tracks: cannot decode %s\n", argv[i]);
            return 1;
        }
        f = fopen(argv[i + 1], "wb");
        ok = f != NULL && silence(f, 2 * PC_SONG_HZ) &&
             fwrite(samples, 4, frames, f) == frames && silence(f, pad);
        if (f != NULL && fclose(f) != 0) {
            ok = 0;
        }
        free(samples);
        if (!ok) {
            fprintf(stderr, "song_tracks: cannot write %s\n", argv[i + 1]);
            return 1;
        }
        printf("%s: %.1f s\n", argv[i + 1], (double)frames / PC_SONG_HZ);
    }
    return 0;
}
