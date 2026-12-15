# Checkpoint - 2026-12-16 00:36 - S3 kickoff: task doc + decision pass

Status: S3 kickoff complete; Proposal 1 (CPU renderer) + small3dlib
owner-approved and recorded (D-S3-1..7); task doc + ROADMAP + memory
reconciled; tree green.

## Done
- Verified state before kickoff: HEAD 42e53a3, tree clean except untracked
  patch_context_tool.py; build no-op; ctest 1/1 (9 suites / 70 tests /
  160708 checks). Context 46% after the compaction reset (hard-deadline
  rule not active).
- Owner gate lifted: "let's do proposal 1 with small3dlib" (2026-12-15,
  restated post-compaction).
- Re-grounded small3dlib (README fetched 2026-12-16 via curl): CC0 1.0 +
  patent/trademark waiver, single header, pure C99, 32-bit integer math
  only (S3L_Unit/S3L_FRACTIONS_PER_UNIT, S3L_USE_WIDER_TYPES option),
  stdint-only deps, no stdio, no heap, pixel output via S3L_PIXEL_FUNCTION
  callback, z-buffer/sort draw modes, near-plane clip strategies, top-left
  rule, Windows IS listed among tested platforms, SDL example in
  programs/level.c. Corrected the earlier note that Windows was untested.
- Wrote docs/tasks/S3_pc_renderer.md (170 lines): S3a renderer foundation
  / S3b track generation / S3c camera+HUD+lap timing / S3d debug view +
  car model + scenery; per-slice task lists + exit criteria; DECIDE
  candidates marked settled by the decision pass.
- Decision pass (no code), recorded as D-S3-1..7 in memory/DECISIONS.md:
  D-S3-1 backend (Proposal 1 + small3dlib, owner-approved; Vulkan
  rejected - no VulkanSDK here, experimental sokol Vulkan backend, hides
  the Saturn CPU pipeline); D-S3-2 SDL2 present layer via CMake
  FetchContent; D-S3-3 engine/graphics/vrx_render.h interface + read-only
  sim coupling + portable headless render core (smoke test = suite 10);
  D-S3-4 fixed 640x480 internal buffer + scaled blit; D-S3-5 slice plan +
  backlog dispositions (debug view -> S3d per D-S2e-4, track format +
  per-surface mu -> S3b, chase camera + HUD -> S3c, setup params post-S3);
  D-S3-6 explicit pipeline stages + per-stage CPU timing, threading OUT of
  S3 (single-thread baseline first, spec principle 5 / section 11);
  D-S3-7 Windows-first present guard (_WIN32), vrx_core + tests stay
  cross-platform.
- ROADMAP.md: S3 section updated with the split + backend decision;
  decision-log entry appended (2026-12-16 S3 kickoff).
- CURRENT_STATE.md rewritten for the S3a handoff.

## In progress
- (nothing - clean handoff)

## Next action
S3a - renderer foundation (task doc "S3a" section): small3dlib compile
probe under zig cc -Wall -Wextra -Werror, then vendor the header under
third_party/small3dlib/ + CMake wiring (FetchContent SDL2, portable
render target, _WIN32-guarded present glue, -Wall -Wextra -Werror on the
vrx exe), vrx_render interface + headless smoke test (suite 10),
placeholder car/ground from sim state, minimal follow camera, per-stage
CPU timing prints.

## Open questions / blockers
- (none - the S3a probe answers the zig cc/Windows compile question; the
  FetchContent+zig cc risk has a recorded fallback in D-S3-2)

## Verify
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  -> 1/1 passed; 9 suites / 70 tests / 160708 checks
- git log --oneline -3 (S3 kickoff docs commit + memory commit on top of
  42e53a3)
- git status --short (clean except ?? patch_context_tool.py)
