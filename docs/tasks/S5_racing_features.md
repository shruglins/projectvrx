# S5 - Racing features (spec Milestone 5)

STATUS: planned, not started. Owner decisions of 2026-12-20 recorded as
D-S5-1..9 in memory/decisions/s5.md; that file has the reasons and limits.

## Scope

| Item | Decision |
|---|---|
| Cars in a race | 6: the player and 5 opponents (D-S5-1) |
| Opponent driving | follow a racing line generated from the circuit, at most one secondary line for overtaking (D-S5-2) |
| Track format | v1 model kept; binary export big-endian and compact, for the Saturn (D-S5-3) |
| Circuits | test circuit plus at least one long "enduro" circuit; total open (D-S5-4) |
| Vehicle tuning | four settings, below (D-S5-5..8) |
| Race modes | open (D-S5-9) |
| Audio, menus | in the spec 15 list, not yet discussed |

## Vehicle tuning

Each setting goes from 1 to 5, default 3.

| Setting | 1 | 3 | 5 |
|---|---|---|---|
| Steering speed | slow | AWAITING OWNER (D-S5-8) | fast |
| Front suspension stiffness | soft | today's car | stiff |
| Rear suspension stiffness | soft | today's car | stiff |
| Tyre hardness | soft | today's car | hard |

What soft and hard tyres trade is AWAITING OWNER (D-S5-7).

## Open before code

- [ ] Owner: steering speed level 3 (D-S5-8).
- [ ] Owner: tyre hardness trade-off (D-S5-7).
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
- [ ] Enduro circuit, circuit selection, visibility by track section.
- [ ] Race modes and menus, audio: after the owner decides.

## Constraints

- engine/ai/ uses no SDL, YAUL or console headers (spec principle 1).
- Same inputs give bit-identical races, 6 cars included.
- Default suspension and tyre settings are bit-identical to the frozen car
  (D-S2c-6).
- No fx32 saturation at any setting.
- Saturn performance with 6 cars is unknown until it is measured in S4.
