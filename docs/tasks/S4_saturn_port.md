# S4 - Saturn port (spec Milestone 4)

STATUS: S4-1..S4-8 done in Ymir (2026-12-20). Open: S4-9 real hardware,
PAL. Build and run: docs/saturn_build.md. Decisions: memory/decisions/s4.md;
later Saturn changes are in memory/decisions/s5.md (D-S5-26..34).

## Since S4-8 (2026-12-20/21)

The plan below is kept as written; these changes came later, with S5:

- Screen 352x240 non-interlaced, the default disc (D-S5-34). The 352 modes
  run both SH-2s at 28.64 MHz instead of 26.87. `VRX_WIDE=0` still builds
  the 320x224 disc.
- The race physics runs on the second SH-2, one picture ahead of the
  drawing (D-S5-33, platforms/saturn/sat_slave.c). Same hashes; one picture
  more input delay. The driven-laps and determinism checks stay on the
  first CPU.
- Faster nearest-segment search on flat and relief circuits, identical
  results (D-S5-27, D-S5-29).
- Six-car 15 s start, Ymir, whole picture in ms: test circuit 22.5 avg,
  0 late; Sidewinder 26.4 avg, 32.5 worst, 0 late; figure 8 28.5 avg, 37.1
  worst, 5 late of 448 (at the limit, D-S5-30, D-OFFM-3).
- The frame-budget and memory tables below are the S4-8 measurement
  (320x224, one CPU, one car).

Goal: one car, one lap of the Prototype 01 circuit, playable on the Saturn at
a stable 30 FPS with 60 Hz physics, using the same engine code as the PC.

## What is already known (measured 2026-12-20, D-S4-2)

Throwaway probe, not in the repo: engine/core, math, physics and world built
with the Saturn compiler (GCC 14.2, -O2) and run for 1800 scripted ticks in
Ymir 0.4.3 with SH-2 cache emulation on.

| | Today's engine | Same engine, tuned |
|---|---|---|
| Physics step, average | 10.5 ms | 3.1 ms |
| Two steps (one 30 FPS frame, 33.3 ms) | 21 ms | 6.2 ms |
| Final state vs the PC build | bit-identical | bit-identical |

- About 70 % of today's cheapest step is the two nearest-segment searches (surface
  and barrier): each candidate segment does two square roots and a division
  that depend only on the track.
- Emulator figures, for one script on one circuit. They rank costs and show
  the plan is feasible; they are not proof of hardware speed (S4-8, S4-9).
- Drawing cost on the Saturn is not measured yet. It is the main unknown.
- 6 fully simulated cars at 60 Hz would be about 37 ms of a 33.3 ms frame even
  when tuned, so the lighter opponent model proposed in D-S5-2 stays the plan.

## Scope

| Item | Plan |
|---|---|
| SDK | YAUL, built from source in WSL2 (D-S4-1) |
| Video | 320x224, NTSC 60 Hz first, PAL later (D-S4-10); now 352x240 (D-S5-34) |
| Physics | shared engine, 60 Hz, bit-identical to the PC (D-S4-4) |
| 3D drawing | VDP1 flat-shaded quads, own backend, no small3dlib (D-S4-5) |
| Sky, ground, HUD | VDP2 (D-S4-6) |
| Input | standard digital pad (D-S4-10) |
| CPUs | master SH-2 only until the profile says otherwise (D-S4-8); race physics now on the second SH-2 (D-S5-33) |
| Out of scope | sound, opponents, menus, textures, CD streaming, 32X |

## Slices (one per session, each ends green)

Every slice: PC build and ctest green, disc image boots in Ymir.

- [x] S4-1 Saturn build. platforms/saturn/ with a YAUL makefile that compiles
      the shared engine/ files in place, plus docs/saturn_build.md (tool
      versions, build and run commands). First disc: the determinism check
      (scripted run, state hashes on screen). The same hashes become a PC
      test, so either side drifting is caught. Builds go to build-saturn/,
      ignored by git. Done when: three hashes match on PC and Saturn.
- [x] S4-2 Faster engine, same results (D-S4-4). Segment length and right
      vector computed once at track init; sideways offset only for the winning
      segment; inline fx32 operations; SH-2 hardware divider behind a
      platform hook; no float in the step (gear). Done when: hashes unchanged,
      all PC tests pass untouched, average step at or below 3.5 ms in Ymir.
- [x] S4-3 Game loop. 60 Hz from vertical blank, two ticks per drawn frame,
      late frames catch up with extra ticks (capped), pad to vrx_sim_input,
      lap timing, values as debug text. Done when: the car can be driven blind
      and a lap is timed.
- [x] S4-4 Renderer seam (D-S4-5). Scene struct kept, framebuffer argument
      moved out of the shared interface; camera, projection and quad list in
      fx32, tested on the PC against the float camera. Done when: the PC
      picture is unchanged and the quad list tests pass.
- [x] S4-5 Road on VDP1. Visible window of road segments, far to near, near
      edge clipped on the CPU, every vertex checked against the VDP1
      coordinate range. Done when: a lap can be driven on a drawn road with
      no flashing or wrapped quads.
- [x] S4-6 Car and trackside. Car as quads (about 52 instead of 104
      triangles), barriers, start gantry; trees only if the frame budget
      allows. Done when: drawing order is right from every chase camera angle.
- [x] S4-7 VDP2 sky, ground and HUD: speed, gear, rpm, lap, last and best
      time. Done when: the HUD matches the PC values.
- [x] S4-8 Profile and tune. Per-stage times on screen, worst-case frame over a
      lap, linker map against the memory table, test with 6 car meshes drawn
      and 6 car steps to size S5. Slave CPU work only if a measured stage needs
      it. Done when: no frame over 33.3 ms in three laps in Ymir.
- [ ] S4-9 Real hardware. Same disc on the owner's consoles: hashes, frame
      times, picture. Discs are loaded with the owner's SAROO (D-S4-10); check
      which image formats it takes. Owner drives and accepts.

## Frame budget at 30 FPS (33.3 ms, master SH-2)

Measured in Ymir 0.4.3 with SH-2 cache emulation, three driven laps, 3999
pictures (S4-8, D-S4-19). Emulator figures: hardware follows in S4-9.

| Stage | Target | Average | Worst |
|---|---|---|---|
| Physics, 2 steps, and lap logic | 7 ms | 4.7 ms | 8.0 ms |
| Camera, road quads | | 3.2 ms | 3.4 ms |
| Car and scenery quads, sorting | | 6.6 ms | 8.7 ms |
| Camera, transform, clip, quad list together | 15 ms | 9.8 ms | 12.1 ms |
| Input, VDP1 commands and upload, HUD | 3 ms | 2.3 ms | 6.1 ms |
| Whole picture | 25.3 ms | 16.9 ms | 21.0 ms |
| Left of 33.3 ms | 8 ms | 16.4 ms | 12.3 ms |

The stages do not have their worst moments together, so the worst picture is
less than the sum. No picture was late. VDP1 draws in parallel: 1.6 ms average,
2.3 ms worst, at most 246 quads (the emulator's VDP1 timing is approximate).

Load test for S5, same laps with six cars, all simulated in full and drawn:

| | One car | Six cars |
|---|---|---|
| One tick of physics for all cars | 2.0 ms | about 12 ms |
| Car and scenery quads | 6.6 ms | 12.2 ms |
| Most quads in a picture | 246 | 372 |
| Pictures per second | 30 | about 12 |

So five more cars cost about 6 ms per picture to draw and fit; their full
physics (about 20 ms per picture) does not. With the worst picture of today,
opponents have about 6 ms per picture for everything but drawing: a lighter
model, as D-S5-2 proposes, or the second SH-2.

## Memory

From the linked program (S4-8), against 1 MB of high work RAM (the other 1 MB
is slower and unused so far):

| Part | Size |
|---|---|
| Code and constants, YAUL included | 127 KB |
| Track: segments, derived values, road edges | 84 KB |
| Scenery placement and projected posts | 51 KB |
| VDP1 commands, quad list, sorting | 44 KB |
| HUD copy in RAM | 5 KB |
| YAUL: heap pool, peripherals, the rest | 53 KB |
| Total | 364 KB |

- Video memory: 64 KB of VDP2 for the HUD bitmap, 13 KB for debug text and the
  sky and ground table; VDP1 commands at most 22 KB.
- The track cap is a platform setting (D-S4-9): 1024 segments here, 256 used.
- The PC renderer's buffers (640x480 RGB888 alone is 900 KB) are not used.

## Exit criteria

1. A full lap is playable in Ymir at a stable 30 FPS, physics at 60 Hz.
2. PC and Saturn reach the same state hash from the same inputs.
3. Frame time and memory tables filled with measured values.
4. The PC game is unchanged: all tests pass and the owner sees no difference.
5. Runs on a real Saturn, loaded through the SAROO (S4-9).

## Owner answers (2026-12-20 01:05, D-S4-10)

SAROO for real hardware, NTSC first, standard pad. No open questions.

## Risks

| Risk | Answer |
|---|---|
| Drawing cost unknown | S4-5 measures the road before the car and scenery are added |
| VDP1 has no depth buffer | road-order drawing, car last; checked from all camera angles |
| VDP1 has no near clipping | clip on the CPU in S4-4/5 |
| Emulator timing is optimistic | hashes and times repeated on hardware in S4-9 |
| Tuning changes handling | state hashes and the existing tests gate S4-2 |
