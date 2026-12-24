# Decisions - countersteer room (owner task 2026-12-24)

## D-CST-1 - Wider steering while countersteering - 2026-12-24 13:49 - by: owner (what), claude (how)

- Owner: "propose a change in order to have room to countersteer", then "yes,
  do it" to the 35 degree proposal.
- Why: the front wheels turned 11.25 deg at most and the tyres are at their
  grip limit about 4 deg later, so past about 15 deg of slide full
  countersteer did almost nothing.
- `front_steer` in `engine/core/vrx_sim.c`: forwards over 3 m/s, sliding more
  than 11.25 deg and steering into the slide, the front wheels point along
  the direction of travel, 35 deg at most (`VRX_SIM_COUNTER_LOCK`; 25 deg is
  the milder setting offered). All other steering is as before. All cars,
  both machines, nothing changed in the platform code; `steering_angle` is
  the wheels' real angle now. Replays keep keys, so they still work.
- Measured on flat ground before writing it (63 slides, gas held, simulated
  driver), slides saved now -> with 35 deg: saloon dry 60 -> 63, wet 43 -> 63;
  buggy dry 57 -> 63, dirt 27 -> 57.
- Left out: tyres that keep more drive in a slide. Saloons then hardly slide
  and the buggy on dirt spins.
- The scripted test driver countersteers too, so its laps changed after wall
  hits. New pins: figure 8 race start 1c42bca2 and lap ebafbf59, Sidewinder
  lap 4945 / 2e103bab, Big Dukes race start 970f0442. Big Dukes: that driver
  comes fifth now, so the test waits for the last car. Sidewinder pictures:
  three spoiled ones allowed, all within 0.7 s of a barrier hit.

## D-CST-2 - 25 degrees instead of 35 - 2026-12-24 14:02 - by: owner (what), claude (how)

- The owner drove 35 degrees and found it too easy: `VRX_SIM_COUNTER_LOCK` is
  25 degrees now, the rest of D-CST-1 stays.
- Slides saved of 63 with gas held: saloon dry 63, wet 59, buggy dry 60,
  dirt 47.
- New pins: Sidewinder lap 4239 / 5a88b2df (the test lets the cars behind the
  test driver finish too), Big Dukes race start d943dc69. Figure 8 as in
  D-CST-1. The Sidewinder picture limit is back to two spoiled ones.
