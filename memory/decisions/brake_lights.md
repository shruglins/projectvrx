# Decisions - brake lights (owner task 2026-12-23)

Owner, 2026-12-23 00:07: "add also "braking lights" to the cars when braking".
Branch brake-lights, from main 9c139f5.

## D-BRK-1 - Brake lights (2026-12-23 00:11) - by: claude

- The existing tail lights of all four cars change to a new bright colour
  (VRX_COLOR_BRAKE_LIGHT 255 70 50) that is never shaded, so they stay
  bright on the dark side too. No new quads on the Saturn. Not drawn in the
  whole-circuit and map cameras, where a car is one quad.
- The player's: on while the brake is applied. In reverse the throttle is
  the brake, so it lights them; reversing with the brake button does not.
- Opponents': body.brake flickers from tick to tick while a car follows the
  line's falling speed (523 changes in a 60 s race on the test circuit).
  Their lights follow the slowing down itself (over 3 m/s^2), evened out over
  some ticks: 87 times in the same race. Looks only: in vrx_opponent, not in
  the race hash.
- On the grid everyone's are on until GO (the race holds the brake).
- Race hashes unchanged. Race quads pin 0xf20dac06 -> 0x45738b9a: colours
  only, the old value comes back with the lights kept off.

## D-BRK-2 - Merged into local main (2026-12-23 00:26) - by: claude

- Owner: "merge". Fast-forward 9c139f5 -> f6812ce, not pushed. No build or
  tests on the merge (D-HUD-2).
- Built before the merge at f6812ce: PC build, ctest, 8 s launch; Saturn text
  331,714, data 164, bss 591,760 = 923,638 of 1,032,192 bytes, 108,554 free.
- Not checked: the lights in a driven race, the Saturn disc running.
