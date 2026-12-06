# Coordinate and angle conventions

STATUS: agreed in subproject S1a (2026-12-06). These decisions are binding for
all later subprojects; changes must be recorded in the ROADMAP decision log.

## World axes and handedness

- **+X = right**, **+Y = up**, **+Z = forward** (direction of travel on the
  track's start line heading).
- The system is therefore **left-handed** (+X cross +Y = -Z). Chosen so the
  intuitive "X right, Y up, Z forward" layout from the S1a task proposal is
  preserved; every rotation below is defined consistently with it.
- Gravity acts along **-Y**.

## Units

All physical quantities use SI units. Fixed-point representation follows
docs/fixed_point.md (Q16.16 unless stated otherwise):

- Position: metres.
- Velocity: metres per second.
- Acceleration: metres per second squared.
- Angular velocity: radians per second.
- Time: seconds (physics tick = 1/60 s).
- Mass/force units are chosen consistently once S2 lands (kg / N); no
  quantity outside this list may use non-SI units.

## Rotations and angle storage

- Angles are stored as **16-bit wrapping turn units**: 1 full turn = 65536
  units, so 1 unit = 360/65536 degrees. Arithmetic wraps modulo 65536.
  (S1b converts these to fixed-point radians for trig lookups.)
- Euler convention: yaw, then pitch, then roll applied to the vehicle.
  - **Yaw** about **+Y**: positive yaw turns the vehicle to the **right**
    (nose moves toward +X).
  - **Pitch** about **+X**: positive pitch raises the **nose**.
  - **Roll** about **+Z**: positive roll dips the **right** side of the car.
- Positive rotation direction is the clockwise sense when looking along the
  positive axis toward the origin (consistent with the left-handed frame).

## Vehicle state coordinate frame

Decided now to avoid rework in S2:

- Vehicle **position** (x, y, z) and **heading angles** are stored in the
  **world frame**.
- Vehicle **velocity and acceleration** (linear) are also stored in the
  **world frame**.
- Chassis-relative (body-frame) quantities - wheel contact points, tyre
  forces, suspension travel - are computed on demand in S2 by transforming
  world vectors with the vehicle orientation. No separate body-frame state
  is kept; the world-frame state is authoritative.
