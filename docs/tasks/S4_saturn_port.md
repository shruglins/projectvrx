# S4 - Saturn port (spec Milestone 4)

STATUS: planned, not started. Decisions: memory/decisions/s4.md (D-S4-1..9).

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
| Video | 320x224, NTSC 60 Hz first (D-S4-3, owner to confirm) |
| Physics | shared engine, 60 Hz, bit-identical to the PC (D-S4-4) |
| 3D drawing | VDP1 flat-shaded quads, own backend, no small3dlib (D-S4-5) |
| Sky, ground, HUD | VDP2 (D-S4-6) |
| Input | standard digital pad first (D-S4-7, owner to confirm) |
| CPUs | master SH-2 only until the profile says otherwise (D-S4-8) |
| Out of scope | sound, opponents, menus, textures, CD streaming, 32X |

## Slices (one per session, each ends green)

Every slice: PC build and ctest green, disc image boots in Ymir.

- [ ] S4-1 Saturn build. platforms/saturn/ with a YAUL makefile that compiles
      the shared engine/ files in place, plus docs/saturn_build.md (tool
      versions, build and run commands). First disc: the determinism check
      (scripted run, state hashes on screen). The same hashes become a PC
      test, so either side drifting is caught. Builds go to build-saturn/,
      ignored by git. Done when: three hashes match on PC and Saturn.
- [ ] S4-2 Faster engine, same results (D-S4-4). Segment length and right
      vector computed once at track init; sideways offset only for the winning
      segment; inline fx32 operations; SH-2 hardware divider behind a
      platform hook; no float in the step (gear). Done when: hashes unchanged,
      all PC tests pass untouched, average step at or below 3.5 ms in Ymir.
- [ ] S4-3 Game loop. 60 Hz from vertical blank, two ticks per drawn frame,
      late frames catch up with extra ticks (capped), pad to vrx_sim_input,
      lap timing, values as debug text. Done when: the car can be driven blind
      and a lap is timed.
- [ ] S4-4 Renderer seam (D-S4-5). Scene struct kept, framebuffer argument
      moved out of the shared interface; camera, projection and quad list in
      fx32, tested on the PC against the float camera. Done when: the PC
      picture is unchanged and the quad list tests pass.
- [ ] S4-5 Road on VDP1. Visible window of road segments, far to near, near
      edge clipped on the CPU, every vertex checked against the VDP1
      coordinate range. Done when: a lap can be driven on a drawn road with
      no flashing or wrapped quads.
- [ ] S4-6 Car and trackside. Car as quads (about 52 instead of 104
      triangles), barriers, start gantry; trees only if the frame budget
      allows. Done when: drawing order is right from every chase camera angle.
- [ ] S4-7 VDP2 sky, ground and HUD: speed, gear, rpm, lap, last and best
      time. Done when: the HUD matches the PC values.
- [ ] S4-8 Profile and tune. Per-stage times on screen, worst-case frame over a
      lap, linker map against the memory table, test with 6 car meshes drawn
      and 6 car steps to size S5. Slave CPU work only if a measured stage needs
      it. Done when: no frame over 33.3 ms in three laps in Ymir.
- [ ] S4-9 Real hardware. Same disc on the owner's consoles: hashes, frame
      times, picture. Needs a way to load our discs. Owner drives and accepts.

## Frame budget at 30 FPS (33.3 ms, master SH-2) - targets, to be measured

| Stage | Target |
|---|---|
| Physics, 2 steps, and lap logic | 7 ms |
| Camera, transform, clip, quad list | 15 ms |
| HUD, input, upload | 3 ms |
| Reserve | 8 ms |

VDP1 draws in parallel and must also finish inside the frame.

## Memory

- The probe is 88 KB of code and constants (with YAUL) and 239 KB of cleared
  data, against 2 MB of main RAM.
- 197 KB of that is the 4096-segment track cap; the circuit uses 256 segments
  (12 KB). The cap becomes a platform setting (D-S4-9).
- The PC renderer's buffers (640x480 RGB888 alone is 900 KB) are not used.

## Exit criteria

1. A full lap is playable in Ymir at a stable 30 FPS, physics at 60 Hz.
2. PC and Saturn reach the same state hash from the same inputs.
3. Frame time and memory tables filled with measured values.
4. The PC game is unchanged: all tests pass and the owner sees no difference.
5. Runs on a real Saturn (S4-9). If no way to load discs is available, the
   owner decides whether S4 can close without it.

## Questions for the owner

1. How can we load our own discs on a real Saturn (S4-9)?
2. NTSC 60 Hz first, PAL later (D-S4-3)?
3. Which controllers do you have: standard pad, 3D Control Pad, wheel
   (D-S4-7)?

## Risks

| Risk | Answer |
|---|---|
| Drawing cost unknown | S4-5 measures the road before the car and scenery are added |
| VDP1 has no depth buffer | road-order drawing, car last; checked from all camera angles |
| VDP1 has no near clipping | clip on the CPU in S4-4/5 |
| Emulator timing is optimistic | hashes and times repeated on hardware in S4-9 |
| Tuning changes handling | state hashes and the existing tests gate S4-2 |
