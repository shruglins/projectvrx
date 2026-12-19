# CURRENT_STATE - Project VRX

Last updated: 2026-12-19 23:17
Last session by: claude (rollover-after-turn physics fix, D-S3-31)
Working tree: DIRTY on purpose - the D-S3-31 fix is uncommitted until the
owner has driven it. Files: engine/physics/vrx_physics.c/.h,
tests/test_scenarios.c, docs/physics.md, docs/sim_harness.md, memory/.
Active profile for next session: owner picks (SMALL-CONTEXT = local model,
LARGE-CONTEXT = Claude) - see AGENTS.md.

## Where we are
M3 / S3a (renderer foundation) is CLOSED. S3b (track generation) runs in
task-per-session mode (PROTOCOL "Task-per-session mode"). Done so far:
S3b-1..S3b-4 and S3b-7 (stadium test circuit, commit 2d099ec), plus the
owner-directed car physical-element visualization (commit 0db3646,
D-S3-25..29). S3b-5 (boundary collision) and S3b-6 (geometry/collision test
suite) are deferred to backlog by owner directive (D-S3-22) but remain S3b
exit criteria. Full per-item S3b narrative (sessions 17-25) is archived
verbatim in memory/checkpoints/2026-12-19_2240_s3b_history_archive.md;
milestone checkpoints are in memory/checkpoints/.

## Active task: NONE
D-S3-31 (car rolled over after a turn) is implemented and green, awaiting
the owner's drive check and commit OK. Do NOT start anything else without an
owner directive.
Latest checkpoint: memory/checkpoints/2026-12-19_2118_car_viz_complete.md.

## Open items (carry-overs, NOT S3b-gating)
1. SDL2d.dll deployment gap: CMake does not copy SDL2d.dll next to vrx.exe
   (it lands in build/_deps/sdl2-build/); a clean build/ fails at launch.
   Candidate fix: POST_BUILD copy in CMakeLists - needs owner nod.
2. patch_context_tool.py (repo root, UNTRACKED): leftover one-shot Unsloth
   Studio patch, unrelated to VRX. Owner decision pending; do not commit or
   delete without an answer.
3. tools/check_context.py: llama-server (port 8888) down at last check;
   local agents fall back to event-based triggers. Claude: not applicable.
4. Keyboard injection from agent sessions is environmentally blocked. The
   owner runs keyboard/drive checks - never retry injection.
5. Spec-9 PC track editor + binary track export deferred to post-S3 backlog
   (D-S3-12). S3b-5/S3b-6 backlog: see D-S3-22; revisit before S3 closes.
6. Agent-shell quirk: zig cc may fail with "unable to resolve zig cache
   directory: AppDataDirUnavailable" - prefix with
   `set ZIG_GLOBAL_CACHE_DIR=build\.zig-cache&&` for cross-builds.
7. PRE-EXISTING ground-quad near-plane artifact (black wedge / missing
   triangle when the camera is inside the +-192 m footprint): recorded as
   D-S3-30 with follow-up options, NOT fixed.
8. Brake and drag use WORLD vz, not speed along the car (vrx_sim.c step,
   vrx_drivetrain_wheel_requests). Measured with D-S3-31 applied: at heading
   180 deg, 1 s of full brake went 16.62 -> 24.10 m/s. NOT fixed; needs an
   owner directive. The brake hold (vrx_sim.c) tests world vz too.

## Verification commands (this machine, Windows)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the .c files explicitly; 27
  sources incl. engine/world/vrx_track_mesh.c; prefix the zig cache env var
  if needed): C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror -Iengine
  -Ithird_party/small3dlib <engine/core,math,physics,graphics,world .c +
  tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Last recorded green (2026-12-19 23:16, D-S3-31): build clean (-Wall -Wextra
-Werror), scenarios suite 7 tests, ctest 1/1, Linux cross-build OK (compiled,
not run). Agents without a shell on this machine cannot re-run these.

## Next action
Owner drives build/vrx.exe (turn at speed, release: the car must settle),
then OKs the D-S3-31 commit. Candidate next tasks (owner picks):
0. Brake/drag heading fix (open item 8).
1. Owner visual check of build/vrx.exe: car wheels/steer/spin AND the S3b-7
   drivable check (stadium circuit, W/S/A/D, R reset) - owner-run.
2. Ground-quad near-plane artifact fix (D-S3-30 follow-ups a..d) - needs
   its own decision pass.
3. S3c order, or backlog S3b-5/S3b-6 (D-S3-22).
First step of ANY new session: verify (git status + build + ctest). Also
review and commit the docs restructure if `git status` shows it uncommitted.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are (SMALL-CONTEXT local model or LARGE-CONTEXT Claude).
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the memory/decisions/ file(s) the chosen task cites (car-viz:
   s3.md D-S3-25..30; ground artifact: D-S3-30; S3b-5/6 backlog: D-S3-22)
   and the S3c/S3d sections of docs/tasks/S3_pc_renderer.md.
2. Verify reality: git log --oneline -5 (expect the docs-restructure commit,
   if made, on top of 0db3646 car-viz and 2d099ec S3b-7), git status --short
   (expect ?? patch_context_tool.py, plus the D-S3-31 files listed under
   "Working tree" if still uncommitted), then build + ctest per this file.
   Both must be green before any edit.
3. Scope - WAIT FOR AN OWNER DIRECTIVE. D-S3-31 awaits the owner's
   drive check + commit OK. Candidates: brake/drag heading fix (open item 8),
   (a) owner visual check (owner-run), (b) ground-quad artifact fix,
   (c) S3c or backlog S3b-5/S3b-6. Do not start any without the directive.
   cmake/ctest are not on PATH (use "C:\Program Files\CMake\bin\").
