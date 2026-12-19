# S3 - PC renderer and track  (spec Milestone 3)

Split into sub-subprojects, one per session. Each has its own task list,
dependencies, exit criterion and DECIDE candidates. Work through ONE per
session. Numeric conventions: docs/fixed_point.md, docs/coordinate_system.md.

Milestone 3 spans the whole of S3. Exit criterion (whole S3): a complete,
playable lap on the test circuit (Prototype 01, spec section 14 acceptance
criteria).

Renderer direction (owner decision, Proposal 1, 2026-12-15): a super simple
CPU software renderer built on small3dlib (CC0/public domain, single header,
pure C99, 32-bit integer math, no dependencies, no heap allocation, pixel
callback output). Chosen over a Vulkan/GPU backend because the Saturn target
has no conventional GPU: the CPU-side pipeline (visibility, clipping, polygon
prep, explicit ordering - spec sections 10/11) is what S4 must port, and a
CPU renderer on PC rehearses exactly that, including where parallelism
(SH-2 master/slave) can later be introduced. Vulkan rejected: no VulkanSDK
on the dev machine, sokol's Vulkan backend is experimental with X11-only
window glue, raw Vulkan is ~1-2k lines of plumbing, and a GPU would hide the
CPU pipeline Saturn needs. See memory/decisions/s3.md D-S3-1.

The renderer may convert fx32 sim state to floats/integers for drawing; the
core stays fx32 (spec principle 1). Renderer reads sim state, never writes
it; the frozen S2c/S2d physics is not modified.

---

## S3a  Renderer foundation (window + small3dlib + car from sim state)

Dependencies: S2 done (M2 exit declared, D-S2e-5). Sim state readable via
vrx_sim_step/vrx_vehicle_state; S2e-a keyboard driver in platforms/pc/main.c.

Task list:
- [x] Probe first: verify small3dlib compiles cleanly under zig cc on
      Windows with -Wall -Wextra -Werror (upstream lists Windows among
      tested platforms, but not under this toolchain) - one throwaway
      probe before CMake wiring (exploration budget, PROTOCOL v5).
- [x] Vendor small3dlib (single header) under third_party/small3dlib/
      (spec section 13 layout); pin the upstream commit in a comment.
- [x] CMake: FetchContent SDL2 (pinned release tag) linked to the PC
      renderer; vrx_core stays SDL-free (spec principle 1, CMakeLists
      comment). First configure needs network (documented). Fold in
      -Wall -Wextra -Werror on the `vrx` exe target (D-S2e-1 backlog).
- [x] engine/graphics/vrx_render.h + vrx_render.c: minimal engine-facing
      renderer interface (spec principle 2): init/resize/frame/shutdown +
      scene struct (car state, track mesh, camera). Portable framebuffer
      render path (small3dlib, stdint-only, no SDL) so it is headless-
      testable; separate CMake target linked into vrx + vrx_tests.
- [x] platforms/pc/pc_render.c: PC present glue - SDL2 window + scaled
      blit of the fixed 640x480 internal buffer (D-S3-4), flat-shaded
      triangles (spec section 10 baseline); _WIN32-guarded (D-S3-7).
- [x] tests/test_render.c: headless smoke test - render one frame through
      the interface with a counting pixel function, assert geometry was
      rasterized; register as suite 10 (runs on all platforms).
- [x] Pipeline stage separation for later parallelism (D-S3-6): scene
      collect -> transform/cull -> rasterize -> present, each with per-stage
      CPU timing output (spec section 16). Threading itself is OUT of S3.
- [x] Placeholder car mesh (box/low-poly) drawn from vrx_vehicle_state
      (position, attitude); ground plane/grid; simple follow camera (if
      integer-math camera jitter appears: S3L_USE_WIDER_TYPES, README
      "Known issues").
- [x] main.c: fixed-timestep sim loop unchanged; render each frame with the
      latest state.
- [x] Windows-first guard (D-S3-7): renderer compiled on _WIN32; Linux
      cross-build of the `vrx` exe keeps the existing terminal driver.
      vrx_core + vrx_tests remain fully cross-platform.
- [x] ROADMAP: S3a ticked when done.
      (2026-12-18: S3a COMPLETE. All 7 exit criteria verified - scene
      render owner-confirmed (D-S3-11, commit 8e8b7da); keyboard drive
      owner-confirmed 2026-12-18 (car accelerates on W; the agent
      session cannot inject keys - 0/800 sightings via keybd_event and
      SendInput, session isolation - so the owner ran the test);
      flat-shaded ground+car at stable frame rate; per-stage timings
      print; ctest green (10 suites); Linux cross-build green after
      tests/test_physics.c got its missing <stdlib.h> (commit
      4998a4a); frozen S2c/S2d physics untouched. ROADMAP decision-log
      entry 2026-12-18; checkpoint memory/checkpoints/
      2026-12-18_0955_S3a_complete.md.)

Exit criterion: a window opens; the car visibly moves/rotates with keyboard
input; ground + car render flat-shaded at a stable frame rate; per-stage
frame timings print; ctest green (10 suites); Linux cross-build of vrx_core +
tests still green; no change to frozen S2c/S2d physics.

DECIDE candidates (settled in the 2026-12-16 decision pass, D-S3-1..7): backend
library (D-S3-1), windowing (D-S3-2), interface placement + read-only sim
coupling (D-S3-3), internal resolution (D-S3-4), slice plan (D-S3-5).

---

## S3b  Track generation (splines + surfaces + boundaries)

Dependencies: S3a done. Spec section 9; docs/track_format.md (stub -> write
now). Spec principle 4 (data-driven content).

Session split (owner, 2026-12-18, D-MEM-6 / PROTOCOL v7): each item below
is its own session - one code commit per item, then the handoff write and
stop; do not start the next item in the same session.

- [x] S3b-1  Write docs/track_format.md: editable source data -> compact
      runtime format (fields decided in the S3b decision pass). The
      decision pass (D-S3-12+: format field set, spline type + sampling
      density, collision approach) runs first in this session, no code.
      (2026-12-18: done - decision pass recorded as D-S3-12..14 in
      memory/decisions/s3.md; docs/track_format.md written; no code.)
- [x] S3b-2  Spline-based closed circuit generation (spec section 9, M3):
      control points -> road mesh (segments, banking/elevation per spec
      section 9). (2026-12-18: done - engine/world/vrx_track.h/.c runtime
      format + uniform closed Catmull-Rom sampler (16 samples/span) +
      provisional 16-point circuit (track_circuit_v1.h/.c) + test suite
      11 (tests/test_track.c); decision pass D-S3-15..16 recorded in
      memory/decisions/s3.md; docs/track_format.md section 4 updated for
      the interpolation semantics.)
- [x] S3b-3  Track rendering: road mesh from the runtime format via the
      S3a interface. (2026-12-18: done - engine/world/vrx_track_mesh.h/.c
      pure-fx32 closed-loop road-mesh builder (D-S3-17) + one new scene
      field draw_track on the S3a interface (D-S3-18): the render core
      reads the v1 track singleton, rebuilds the mesh per frame while
      visible, renders it one model (8192 verts max, no culling) with a
      +0.125 m anti-z-fight lift (ground drops equally when the track is
      on) and a per-surface flat palette; main.c initialises the
      provisional circuit and sets draw_track. Tests: render_track_mesh
      (suite 10 -> 7) + track road-mesh build (suite 11 -> 4); decisions
      D-S3-17..18 in memory/decisions/s3.md.)
- [x] S3b-4  Per-surface mu groundwork (backlog carry): road vs grass
      surfaces; grass = meaningful grip reduction (spec 14 criterion 5).
      mu is already a tyre-model parameter (D-S2c-3) - no physics retune.
      (2026-12-18: done - decision pass D-S3-19..21; stateless windowed
      vrx_track_detect() in engine/world (D-S3-19), hint+surface in
      vrx_sim_state with mu at the vrx_sim.c tyre-solve call (D-S3-20),
      suite-11 tests incl. brake-to-stop grip comparison: road 5.96 m vs
      grass 11.09 m, ratio 1.86 (D-S3-21); no physics retune.)
- [x] S3b-5  Track boundary collision: the car cannot drive off
      indefinitely (spec 14 criterion 6); surface detection feeds mu into
      the sim. (2026-12-19: done - barrier 9 m beyond the road edge, planar
      impulse response, D-S3-34..35.)
- [x] S3b-6  Track geometry/collision tests (spec section 16 required
      testing). (2026-12-19: done - tests/test_collision.c, 11 tests,
      D-S3-36.)
- [ ] S3b-7  One test circuit (Prototype 01 test circuit, spec section
      14). "Drivable" verification needs the owner - keyboard injection
      is blocked from agent sessions.
      (2026-12-19: code committed - stadium "0" circuit (D-S3-23) in the
      same table slot, suite-11 shape test test_track_circuit_p01 green
      (D-S3-24), build + ctest + Linux cross-build green. Box stays
      unchecked until the OWNER runs the drivable check.)

Exit criterion: the closed spline circuit renders and is drivable; grass
reduces grip measurably in tests; boundaries contain the car; track tests
in ctest; ctest green.

DECIDE candidates (settle in the S3b decision pass before code): track
format v1 field set; spline type (Catmull-Rom vs Bezier) + sampling density;
collision approach (segment-based vs signed distance).

---

## S3c  Camera + HUD + lap timing

Dependencies: S3b done. Spec M3 (chase camera, lap timing, HUD) + section
14 (speed/RPM/gear/lap-time HUD).

- [x] Third-person chase camera: follow distance/height, smoothing,
      look-ahead (camera model settled in the S3c decision pass).
- [x] HUD: speed, RPM, gear, lap time.
- [x] Lap timing: checkpoints/finish line from the track format; lap
      counter + last/best lap.
- [x] HUD rendering path (overlay in the pixel buffer vs ortho pass -
      settled in the S3c decision pass).
      (2026-12-19: S3c code done, decisions D-S3-33 and D-S3-37..42.
      Owner drive check of camera feel and HUD in build/vrx.exe open.)

Exit criterion: chase camera stable at speed; HUD shows speed/RPM/gear/lap
time; lap detection works on the test circuit; ctest green.

DECIDE candidates: camera model (spring-damped follow vs rigid offset); HUD
draw method; lap-checkpoint representation.

---

## S3d  Debug view + car model + scenery (spec 14 / M3 remainder)

Dependencies: S3c done. Carries the D-S2e-4 deferral (full spec 14 debug
view) into S3.

- [x] Spec 14 debug telemetry view (D-S2e-4): per-tyre slip angle +
      longitudinal slip, suspension travel, tyre force estimates, physics
      update time, rendering frame time. Needs engine plumbing - slip/
      forces/loads are per-step locals (D-S2b-7a); expose via an additive
      read-only telemetry snapshot (mechanism settled in the S3d decision
      pass; must not perturb the frozen step).
      (2026-12-19: done - F1 toggles it; D-S3-43..45, suite 15.)
- [x] Car model: low-poly mesh replacing the placeholder box (spec M3);
      basic scenery (spec M3).
      (2026-12-19: car-mesh portion DONE - owner directive D-S3-25,
      decisions D-S3-25..29, commit 0db3646: CoM-origin mesh with 4
      hex-prism wheels, steer/suspension/wheel-spin wiring, per-part
      palette, 4 new render tests. Struts dropped (invisible inside the
      wheel). Scenery DONE 2026-12-19: boundary barrier, trees, start
      gantry and line, sky - D-S3-47/48.)
- [x] Spec section 16 per-frame CPU timing + memory accounting for the
      render path. (2026-12-19: done - D-S3-45/46.)
- [ ] Prototype 01 acceptance check against spec section 14 (all 8
      criteria). Agent evidence 2026-12-19; box waits for the owner drive:
      1 full lap: simulated lap 45.07 s (suite 13) - OWNER to drive one.
      2 steering stable/tunable: suite 9 corner + balance tests; OWNER feel.
      3 weight transfer: system_weight_transfer (suite 8), debug view loads.
      4 under/oversteer: suite 9 balance + slide tests. Power oversteer is
        not reachable with the frozen drive split (memory/decisions/s2e.md).
      5 grass grip: suite 11, stopping distance x1.86.
      6 boundaries: suite 12, 9 x 60 s flat out, contained.
      7 tests automatic: ctest, 15 suites.
      8 core without SDL: vrx_core links no SDL; Linux cross-build compiles.

Exit criterion: all 8 spec section 14 acceptance criteria demonstrable;
debug view toggleable; ctest green. M3 EXIT: complete playable lap on the
test circuit.

DECIDE candidates: telemetry exposure mechanism; debug-view toggle key; car
mesh authoring (hand-written C arrays vs converter tool - spec section 13
mentions tools/model_converter, likely overkill for low-poly).

---

## Backlog carried into S3 (not S3-gating)

- Steering rack (D-S2d-7) + full D-S2d-9 battery.
- Balance retune only if a later milestone wants it (D-S2e-3).
- Runtime setup parameters - post-S3.

## Out of scope for S3 (spec discipline)

- AI opponents, multiple cars, multiple tracks, elaborate scenery until the
  spec section 14 criteria are met (spec section 14 explicit).
- Saturn work (S4), 32X (S6).
- Threading/parallelism implementation - S3 instruments only (D-S3-6);
  threading experiments follow profiling, with Saturn prep in mind.