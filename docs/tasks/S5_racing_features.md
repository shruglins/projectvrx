# S5 - Racing features (spec Milestone 5)

STATUS: S5-1..S5-5 code done on branch s5-race-field (2026-12-20, owner
directive D-S5-13); S5-6 and later not started. Decisions D-S5-1..19 in
memory/decisions/s5.md; that file has the reasons and limits.

## Scope

| Item | Decision |
|---|---|
| Cars in a race | 6: the player and 5 opponents (D-S5-1) |
| Opponent driving | follow a racing line generated from the circuit, at most one secondary line for overtaking (D-S5-2) |
| Track format | v1 model kept; binary export big-endian and compact, for the Saturn (D-S5-3) |
| Circuits | test circuit plus at least one off-road circuit; total open (D-S5-11) |
| Vehicle tuning | four settings, below (D-S5-5..8, 10) |
| Race modes | open; circuit and off-road modes, or two games, being considered (D-S5-12) |
| Audio, menus | in the spec 15 list, not yet discussed |

## Vehicle tuning

Each setting goes from 1 to 5, default 3.

| Setting | 1 | 3 | 5 |
|---|---|---|---|
| Steering speed | slow | somewhat slower than today | about today's steering |
| Front suspension stiffness | soft | today's car | stiff |
| Rear suspension stiffness | soft | today's car | stiff |
| Tyre hardness | soft | today's car | hard |

Soft tyres: more peak grip, lazier response. Hard tyres: less peak grip,
sharper response. The owner drives the new default steering before its value
is fixed (D-S5-10).

## Open before code

- [x] Owner: steering speed and tyre hardness (settled, D-S5-10).
- [ ] Owner: one game with two modes, or two games (D-S5-12). Not blocking.
- [ ] Off-road ground: how height, slopes and bumps reach the wheels, and
      which loose surfaces to add (D-S5-11).
- [x] Opponent motion model: light line follower (D-S5-14, from the S4
      timings in D-S4-19).
- [ ] Probe: does front/rear stiffness change the handling? (D-S5-6)
- [x] Car-to-car contact: three circles per car, planar impulse; stuck
      opponents go back on the line (D-S5-17).
- [ ] Compact track layout, version 2 (D-S5-3), with S4 measurements.

## Work outline

Items 1-5 numbered S5-1..S5-5 (D-S5-13); the rest are numbered when the
owner starts them.

- [x] S5-1 Several cars: sim state, lap state and render scene per car;
      fixed update order. engine/ai/vrx_race, vrx_opponent; opponents drawn
      on the PC and the Saturn quad path, depth-sorted with the scenery.
- [x] S5-2 Racing line and overtaking line generation from the segments,
      with target speeds. engine/ai/vrx_line.
- [x] S5-3 Opponent control: follow the line, switch to overtake, keep
      distance. engine/ai/vrx_opponent.
- [x] S5-4 Car-to-car contact. engine/physics/vrx_contact; stuck-opponent
      recovery.
- [x] S5-5 Starting grid, race positions, countdown, PC race HUD; PC and
      Saturn games run a six-car race (R / START restart from the grid).
- [ ] Tuning: spring rate rescale, steering rack (D-S2d-7), setup parameters,
      tests at the lowest, default and highest level of each setting.
- [ ] Off-road ground physics: height, slopes, bumps, loose surfaces.
- [ ] Off-road circuit, circuit selection; visibility by track section if
      the circuit is long.
- [ ] Race modes and menus, audio: after the owner decides.

## S5-1..S5-5: how it was checked (2026-12-20, by claude)

- Linux container, gcc 13: vrx_tests 18 suites PASS (new suite 18, race:
  20 tests). Built with -Wno-type-limits and -lm added locally: gcc 13
  flags tests/test_render.c:107 and vrx_camera.c needs libm there; both
  are older than S5 and the owner's Windows toolchain does not hit them.
- Race suite also clean under -fsanitize=undefined,address, and the new
  engine files compile warning-free with gcc and clang at -O2.
- platforms/pc/main.c: Windows path compiled against stub windows.h and
  run headless with stub pc_render (pictures looked at: grid, opponents in
  their colours, race panel); Linux path compiled.
- platforms/saturn/sat_game.c: syntax-checked against a stub yaul.h only.
  NOT built with YAUL and NOT run in Ymir; Saturn timings with five
  opponents are not measured.
- Not done: Windows build + ctest, driving it (owner), Saturn disc.

Measured in the container: opponents lap circuit v1 in 22.5-24.5 s
(skill 1.00-0.94); a scripted full-physics driver on the same line does
22.6-23.5 s; a player at full throttle riding the outside barrier does
about 23.2 s, faster than the default field (D-S5-19).

## Constraints

- engine/ai/ uses no SDL, YAUL or console headers (spec principle 1).
- Same inputs give bit-identical races, 6 cars included.
- Default suspension and tyre settings are bit-identical to the frozen car
  (D-S2c-6).
- Flat ground stays bit-identical when slopes and bumps are added.
- Off-road differences are data (surfaces, setup, circuit), not special
  branches in the physics (D-S5-12).
- No fx32 saturation at any setting.
- Saturn performance with 6 cars is unknown until it is measured in S4.
