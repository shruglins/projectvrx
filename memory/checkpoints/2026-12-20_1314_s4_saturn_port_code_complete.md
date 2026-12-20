# Checkpoint - 2026-12-20 13:14 - S4-1 to S4-8 done   (by: claude)

Status: the Saturn port runs in Ymir at 30 FPS on s4-saturn-port, one commit
per step. Not pushed, not merged.

## Done
- S4-1..S4-8, decisions D-S4-11..19, measured tables in
  docs/tasks/S4_saturn_port.md.
- ctest 1/1 (17 suites); Linux cross-build of the tests passes in WSL.
- Disc: determinism check, three laps and HUD values equal to the PC.

## In progress
- none

## Next action
Owner: S4-9 on real consoles; push and merge decision.

## Open questions / blockers
- Real pad presses on the disc were never tested (owner check).
- VDP1 times come from the emulator and may be optimistic.

## Verify
CURRENT_STATE.md "Verification commands"; docs/saturn_build.md for the disc.
