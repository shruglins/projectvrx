# Sound effects

35 effects made by `tools/gen_sfx.py` (numpy + scipy). They are pure
synthesis: no recordings, nothing to credit. Change a sound in the script and
run it again; do not edit the files here. `tools/check_sfx.py` measures them.
The game does not play any of this yet, and nobody has judged the sounds by
ear except where `memory/decisions/sound.md` says so.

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
| Saloon engine (6 files) | 41,292 |
| Buggy engine (6 files) | 41,292 |
| Opponent engines (2 loops) | 6,280 |
| Skids, grass, dirt, mud splash | 90,432 |
| Hits, landings, bottoming out | 56,704 |
| Countdown, finish, best lap | 62,868 |
| Menu | 10,932 |
| **Everything** | **309,800 (302.5 KB)** |
| **Left over** | **214,488 (209.5 KB)** |

Loading only the player's own engine leaves 249.8 KB. Music played as CD audio
tracks needs no sound RAM, so the rest is for a sound program or a sequencer
with instruments. If more room is needed, the finish jingle is the first to
halve (37 KB; 11025 Hz makes it 19 KB).

## Playing a sample on the SCSP

Not tried on a Saturn or in Ymir yet. The SCSP registers and sound RAM are
on the SH-2's bus (0x25B00000 and 0x25A00000), so the game should be able to
start these samples itself, with no 68000 program. Slot registers, 0x20 bytes
per slot:

| Offset | Value |
|---|---|
| 0x00 | `0x1810 \| (addr >> 16)`, plus `0x0020` for a loop: key on, 8-bit, normal loop |
| 0x02 | `addr & 0xFFFF` |
| 0x04, 0x06 | LSA = `saturn_lsa` (0), LEA = `saturn_lea` (in samples) |
| 0x08, 0x0A | `0x001F`, `0x3C14`: full level at once, short release |
| 0x0C | TL, attenuation in 0.375 dB steps: `-mix_gain_db * 8 / 3`, 255 = silent |
| 0x10 | pitch: `saturn_pitch_reg`, or the value from `sfx_pitch` below |
| 0x16 | `0xE000 \| pan << 8` |

Leave slots 16 and 17 alone when CD audio plays: their effect-send bits set
the CD level.

Slots needed at the worst moment: 4 player engine + 2 opponents + 1 skid +
1 rolling + 1 splash + about 4 one-shots = 13 of 32.

## Engine

The four loops overlap. Keep all four keyed on, set all four pitches from the
rpm every picture, and let TL choose which are heard (0 to 2 at a time):

| Loop | Fades in (rpm) | Fades out (rpm) |
|---|---|---|
| `_idle` | - | 1100 - 1600 |
| `_low` | 1100 - 1600 | 2500 - 3100 |
| `_mid` | 2500 - 3100 | 4300 - 5000 |
| `_high` | 4300 - 5000 | - |

Use an equal-power fade (sine/cosine; half way both are at -3 dB). A small TL
table with 16 steps is enough. Pull the level down about 5 dB off throttle.

Pitch needs no division. `saturn_rpm_k` is in the manifest:

```c
uint32_t inc = ((uint32_t)rpm * K) >> 12;   /* rpm whole number; 0x10000 = 44100 Hz */

uint16_t sfx_pitch(uint32_t inc)            /* inc must not be 0 */
{
    int oct = 0;
    while (inc < 0x10000)  { inc <<= 1; oct--; }
    while (inc >= 0x20000) { inc >>= 1; oct++; }
    return (uint16_t)(((oct & 15) << 11) | ((inc >> 6) & 0x3FF));
}
```

- Gear shift: play `_shift` once, drop the loops to 20 % for about 0.18 s and
  bring them back over the next 0.1 s.
- Rev limiter: from 6500 rpm swap the loops for `_limit`; go back below 6300.
  The physics has no limiter (it only holds the torque), so this is sound only.
- On the PC the playback speed is `rpm / base_rpm`.

## Opponent engines and Doppler

One slot and one small loop per opponent, for all revs. Give slots to the two
nearest cars only. Every picture, for each of the two:

1. `d` = distance to the player's car. Approximate it as
   `max(|dx|,|dz|) + 3/8 * min(|dx|,|dz|)`, at least 3 m.
2. `closing` = -(dx * dvx + dz * dvz) / d in m/s, where dx, dz and dvx, dvz
   are the opponent's position and velocity minus the player's.
   Positive = coming closer.
3. Pitch: `inc = (rpm * K) >> 12`, then
   `inc += ((int32_t)(inc >> 4) * (closing_fx32 >> 7)) >> 12`, with
   `closing` held within +-40 m/s first. Keep the cast: `closing` is signed. That is a shift of closing/128.
4. Volume: full up to 4 m, then 16 TL steps (6 dB) quieter for each doubling
   of the distance. Silent (free the slot) past about 80 m.
5. Pan from the side the car is on.

The shift is about 2.7 times the real one (closing/343). Cars in a race pass
at 5 to 15 m/s, where the real shift is under one semitone and is hardly
noticed. For true physics use `closing_fx32 / 343` in place of the `>> 7`.

If the opponent's rpm is not simulated, derive it from its speed and the
gearbox ratios (`vrx_drivetrain.h`).

## When to play what

The numbers are starting points, not tested in the game.

| Sound | Trigger |
|---|---|
| `skid_asphalt` / `skid_mud` / `skid_gravel` | tyre slip over a limit, picked by surface (asphalt, kerbs / dirt, mud, grass / gravel); level from the slip |
| `roll_grass` / `roll_dirt` | on grass / on dirt or gravel; level and up to +-30 % pitch from speed |
| `mud_splash` | on mud over 3 m/s; level from speed |
| `hit_car_*`, `hit_wall_*` | first picture of a contact; speed change 1 - 5 m/s light, above heavy |
| `land_soft` / `land_hard` | all wheels were off the ground, now touching; fall speed over 1 / 3 m/s |
| `bottom_out` | suspension reaches its stop; at most once per 0.3 s |
| `count_beep` x3, `count_go` | 3, 2, 1 and GO |
| `finish_jingle`, `best_lap` | finish line; lap time beats the best |
| `menu_*` | cursor, choice, back, locked entry |
