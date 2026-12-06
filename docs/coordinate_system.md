# Coordinate and angle conventions

STATUS: stub - to be completed in subproject S1a (see docs/tasks/S1a_fixed_point.md).

Decisions to record here before S1 code lands:

- World axes and handedness.
- Units (position m, velocity m/s, acceleration m/s^2, angular velocity rad/s).
- Rotation axis per Euler component and positive direction of each.
- Angle storage: 16-bit wrapping turn units (1 turn = 65536).
- Vehicle state frame (world vs chassis-relative).
