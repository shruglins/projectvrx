# Sound effects

36 effects made by `tools/gen_sfx.py` (numpy + scipy). They are pure
synthesis: no recordings, nothing to credit. Change a sound in the script and
run it again; do not edit the files here. `tools/check_sfx.py` measures them.
The game plays them through `engine/audio` (D-SND-6). The owner has called all
but the engines placeholders, to be revisited.

| Path | What |
|---|---|
| `pc/*.wav` | mono, 44100 Hz, 16-bit; loops carry loop points (`smpl` chunk) |
| `saturn/*.pcm` | mono, signed 8-bit, no header, 22050 or 11025 Hz |
| `manifest.csv` | name, use, length, rates, bits, loop points, bytes, gain, engine values |

PC and Saturn files of one sound last equally long, and every loop covers its
whole file. A Saturn file is `saturn_samples` long plus 4 guard samples (the
SCSP reads ahead to interpolate; a loop repeats its start there), padded to 4
bytes. `mix_gain_db` is a suggested level; the files are all recorded loud to
use the 8 bits.

## Sound RAM (512 KB)

| Group | Bytes |
|---|---:|
| Saloon engine and its opponent loop | 45,076 |
| Buggy engine and its opponent loop | 45,076 |
| Skids, grass, dirt, mud splash | 90,432 |
| Hits, landings, bottoming out | 56,704 |
| Countdown, finish, best lap | 62,868 |
| Menu | 10,932 |
| Rain (D-RAIN-7) | 17,204 |
| **Everything** | **328,292 (320.6 KB)** |
| **Left over** | **195,996 (191.4 KB)** |

The game loads everything at boot, from the file SOUND.BIN on the disc
(D-SND-9), straight into sound RAM; main memory holds none of it. Music played as CD audio tracks needs no
sound RAM. If more room is needed, the finish jingle is the first to halve
(37 KB; 11025 Hz makes it 19 KB).

## In the game

| File | What |
|---|---|
| `engine/audio/vrx_sound.c` | what plays when, levels, engine crossfade, Doppler; the numbers to tune |
| `engine/audio/vrx_sound_bank.*`, `vrx_sound_files.h` | written by `gen_sfx.py` from the same data as the manifest |
| `engine/audio/vrx_sound_mix.c` | software mixer, used by the PC |
| `platforms/pc/pc_sound.c` | SDL output |
| `platforms/saturn/sat_sound.c` | loads the samples at boot; SCSP slots, written by the first SH-2 |
| `platforms/saturn/sat_cd.c` | reads files from the disc |

Engine values in the manifest are in "sound rpm": game rpm * 146 / 256 + 250
(D-SND-5). Speed of a loop: `(sound_rpm * saturn_rpm_k) >> 12`, 0x10000 =
44100 Hz. After changing a sound, run `gen_sfx.py`, then rebuild both games
(the Saturn build makes SOUND.BIN again by itself).
