# S1b - Vectors, matrices, trig - Task list

Goal: complete fixed-point vector/matrix/trig library, validated against a
floating-point reference. Depends on S1a.

## A. Vectors (engine/math/fx_vec3.h/.c)
- [ ] add, sub, scale, dot, length (squared first; sqrt in fixed-point-safe form),
      normalize with zero-vector guard.
- [ ] Cross product (used later for torque/tyre directions).
- [ ] Tests: magnitude/direction identities, orthogonality, degenerate cases.

## B. Matrices / rotations (engine/math/fx_mat3.h/.c)
- [ ] 3x3 matrix: identity, multiply, transpose, transform vector, normalise
      (orthonormalise) rows.
- [ ] Yaw/pitch/roll rotations built from wrapping turn units; axis-angle or
      Euler - follow docs/coordinate_system.md.
- [ ] Wide intermediate products everywhere; document precision behaviour.
- [ ] Tests: rotate a vector by known angles (90 deg exact), rotation matrix
      orthonormality, round-trip yaw/pitch/roll vs FP reference.

## C. Trigonometry (engine/math/fx_trig.h/.c)
- [ ] 16-bit turn-unit angle type (u16 wrapping) + helpers (sin/cos/atan2).
- [ ] Lookup table (sine quarter-wave, interpolation) with MEASURED max error
      documented; alternative bounded approximation if LUT insufficient.
- [ ] Tests: max error over full turn vs FP, monotonicity of atan2, known values.

Exit criterion (spec M1): mathematical operations pass tests over intended
racing-world ranges; FP-comparison tolerance table recorded in docs.
