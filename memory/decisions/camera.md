# Decisions - close chase camera (owner task 2026-12-20)

Not an S5 slice: an owner task ("change the camera to something similar to
this screenshot, the car you drive is much closer to the camera"; the
screenshot is Gran Turismo 1's chase view). Branch camera-closer-chase,
worktree .worktrees/camera-closer-chase (another session was working in the
main checkout).

## D-CAM-1 - Close, low chase view (TIMESTAMP) - by: claude

- Same camera on both machines, float on the PC (vrx_camera.c) and fixed
  point on the Saturn (vrx_camera_fx.c); the smoothing (D-S3-37, 49, 50)
  is untouched, only where the camera sits and looks:
  | | before (D-S3-37) | now |
  |---|---|---|
  | behind the car | 7.5 m + 0.05 m per m/s | 4.4 m + 0.02 m per m/s |
  | above the CoM | 2.8 m | 1.45 m |
  | looks ahead | 2.0 m + 0.15 m per m/s | 6.0 m + 0.1 m per m/s |
  | look-at height | 0.6 m | 0.9 m |
- Result: the car fills the lower middle (about 38 % of the width), the
  horizon sits a little above the middle, like the screenshot. The car's
  rear is about 2.1 m from the camera, far from the 0.5 m near plane.
- Picked from PC pictures of the real race (tools/camera_preview.c), four
  candidates side by side; 3.8 m was too close, 4.8 m too far.
- Fixed point: per-speed terms are speed / 50 and speed / 10. The Saturn
  camera stays within 0.3 mm of the float one (suite 18).
- Visual only: every race hash and lap result is unchanged.
- Tests adapted: suite 14 (camera starts more than 4 m behind; distance at
  speed within 4.3..5.6 m) and the recorded quad list of the race start
  (suite 18, 0x898784d2 -> 0x865022ce: different camera, different quads).

## D-CAM-2 - PC: exact depth per pixel (TIMESTAMP) - by: claude

- With S3L_FLAT 1 small3dlib gave a whole triangle one depth, the mean of
  its corners. From the close camera the big road triangle under the car
  (clipped at the near plane) then won over the car's lower body: on the
  PC the car looked sunk into the road, and the figure-8 picture test
  (suite 18) found 45636 wrong pixels against the Saturn (limit 16094).
- Now S3L_FLAT 0 with S3L_PERSPECTIVE_CORRECTION 1 (exact). Colours are
  still one per triangle.
- Overflow fix (cam-1b): the Windows debug build (zig cc, which traps
  signed overflow) stopped in S3L_interpolateFrom0 with mode 1:
  "103948 * 32751 cannot be represented in type 'S3L_Unit'" on large
  triangles near the camera. The Linux -O2 build had wrapped silently.
  Mode 2 (approximate, every 32 pixels) was tried and overflows too, in
  S3L_drawTriangle (b1PC, "-443 * 11669504"), so it was dropped. Kept mode
  1 and made that one product 64-bit in third_party/small3dlib/small3dlib.h
  (comment "VRX: ... (D-CAM-2)"). The debug ctest then passes with no
  other overflow, and the picture tests give the same counts as below.
  No green ground streaks on the far road (PC picture at tick 480,
  .worktrees/_camera_preview/pc/).
- With depth per pixel the huge ground quad (clipped at the near plane)
  streaked through the road far ahead, and showed above the figure 8's road
  where it dips below y = 0. So the ground is now drawn first in a pass of
  its own and the depth buffer is cleared before the rest: the ground never
  hides anything, like the Saturn's VDP2 ground.
- Cost on the PC (Linux container, -O2, 1200 frames of both circuits):
  1.77 ms -> 3.03 ms per frame, measured before the 64-bit fix; not
  measured again on Windows. Nothing changes on the Saturn.
- Side effect, better: the circuit-v1 picture test (suite 18) drops from
  3510 to 225 wrong pixels; the figure-8 test is at 15470 (limit 16107).

## D-CAM-3 - Checks (TIMESTAMP) - by: claude

- Filled in from the Windows run: PC build + ctest, Saturn build, runner
  commands, frame times before/after. See CURRENT_STATE.
