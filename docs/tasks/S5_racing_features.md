# S5 - Racing features (spec Milestone 5)

STATUS: planned, not started. Owner decisions of 2026-12-20 recorded as
D-S5-1..12 in memory/decisions/s5.md; that file has the reasons and limits.

## Scope

| Item | Decision |
|---|---|
| Cars in a race | 6: the player and 5 opponents (D-S5-1) |
| Opponent driving | follow a racing line generated from the circuit, at most one secondary line for overtaking (D-S5-2) |
| Track format | v1 model kept; binary export big-endian and compact, for the Saturn (D-S5-3) |
| Circuits | test circuit plus at least one off-road circuit; total open (D-S5-11) |
| Vehicle tuning | four settings, below (D-S5-5..8, 10) |
| Race modes | open; circuit and off-road modes, or two games, being considered (D-S5-12) |
| Audio, menus | in the spec 15 list, not yet discussed |

## Vehicle tuning

Each setting goes from 1 to 5, default 3.

| Setting | 1 | 3 | 5 |
|---|---|---|---|
| Steering speed | slow | somewhat slower than today | about today's steering |
| Front suspension stiffness | soft | today's car | stiff |
| Rear suspension stiffness | soft | today's car | stiff |
| Tyre hardness | soft | today's car | hard |

Soft tyres: more peak grip, lazier response. Hard tyres: less peak grip,
sharper response. The owner drives the new default steering before its value
is fixed (D-S5-10).

## Open before code

- [x] Owner: steering speed and tyre hardness (settled, D-S5-10).
- [ ] Owner: one game with two modes, or two games (D-S5-12). Not blocking.
- [ ] Off-road ground: how height, slopes and bumps reach the wheels, and
      which loose surfaces to add (D-S5-11).
- [ ] Opponent motion model: light line follower or the full physics step
      (D-S5-2). Needs Saturn timings from S4.
- [ ] Probe: does front/rear stiffness change the handling? (D-S5-6)
- [ ] Car-to-car contact: response and cost. No reverse gear exists
      (D-S2d-6), so stuck or blocked cars need a recovery rule.
- [ ] Compact track layout, version 2 (D-S5-3), with S4 measurements.

## Work outline (slices to be numbered when S5 starts)

- [ ] Several cars: sim state, lap state and render scene per car; fixed
      update order.
- [ ] Racing line and overtaking line generation from the segments, with
      target speeds (engine/ai/).
- [ ] Opponent control: follow the line, switch to overtake, keep distance.
- [ ] Car-to-car contact.
- [ ] Starting grid, race positions.
- [ ] Tuning: spring rate rescale, steering rack (D-S2d-7), setup parameters,
      tests at the lowest, default and highest level of each setting.
- [ ] Off-road ground physics: height, slopes, bumps, loose surfaces.
- [ ] Off-road circuit, circuit selection; visibility by track section if
      the circuit is long.
- [ ] Race modes and menus, audio: after the owner decides.

## Constraints

- engine/ai/ uses no SDL, YAUL or console headers (spec principle 1).
- Same inputs give bit-identical races, 6 cars included.
- Default suspension and tyre settings are bit-identical to the frozen car
  (D-S2c-6).
- Flat ground stays bit-identical when slopes and bumps are added.
- Off-road differences are data (surfaces, setup, circuit), not special
  branches in the physics (D-S5-12).
- No fx32 saturation at any setting.
- Saturn performance with 6 cars is unknown until it is measured in S4.
