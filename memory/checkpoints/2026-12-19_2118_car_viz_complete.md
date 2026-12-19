# Checkpoint 2026-12-19 21:18 - car physical-element visualization complete (D-S3-25..29); ground artifact recorded (D-S3-30)

## What happened this session (session 25)
1. Implemented the owner-directed car physical-element visualization
   (D-S3-25; decisions D-S3-26..29 from the earlier decision pass):
   - engine/graphics/vrx_render.c/.h: car mesh origin moved to the CoM
     (fixes the 0.45 m floating-box bug), 4 hex-prism wheels (64 verts /
     104 tris, one car model, culling off), per-part palette by
     triangleIndex range (body+nose red, tyres near-black), scene gains
     car_steer / wheel_suspension[4] / wheel_speed[4] / sim_tick, per-frame
     car mesh rebuild with steering in body space, visual-only wheel-spin
     float accumulator (reset on tick regression + init). Struts dropped
     mid-implementation: the hex wheel surrounds them, they can never be
     visible; suspension reads as wheel-centre travel.
   - platforms/pc/main.c: scene_from_sim wiring.
   - tests/test_render.c: suite-10 refresh (static ride height +
     suspension lengths in base_scene/fixed cams) + 4 new deterministic
     tests (wheels visible, steering visible, suspension response, spin
     advances).
2. Gates green: build clean (-Wall -Wextra -Werror), render suite 11
   tests / 160741 checks, ctest 1/1, Linux cross-build OK (26 sources).
3. Visual verification via new probe tools/debug_car_render.c (kept,
   compiled manually): wheels on ground, steer, suspension response and
   spin all render correctly. Side-finding: PRE-EXISTING ground-quad
   near-plane artifact (black wedge / missing triangle with the camera
   inside the +-192 m footprint; reproducible with car-culled
   ground-only frames; visible in the in-game follow view). Task diff
   touches only the untouched S3a ground path. Experiment with
   S3L_USE_WIDER_TYPES=1 changes the artifact shape -> not plain int32
   overflow. Recorded as D-S3-30 with follow-up options; NOT fixed here.
4. Commits: 0db3646 (code+probe), this memory commit. Task-doc S3d
   car-model bullet annotated; box stays unchecked (scenery + debug
   view remain).

## Verified state at checkpoint
- git log: 0db3646 car-viz code on top of 2d099ec (S3b-7 code).
- git status: clean except ?? patch_context_tool.py (open item 2).
- build + ctest + Linux cross: green (commands in CURRENT_STATE).

## Next action
None - no active task. Owner visual check pending (build/vrx.exe:
car wheels/steer/spin + S3b-7 drivable check); candidate next tasks:
ground-artifact fix (D-S3-30), S3c order, or backlog S3b-5/6 - owner
picks. See CURRENT_STATE "Next action" and the handoff prompt.
