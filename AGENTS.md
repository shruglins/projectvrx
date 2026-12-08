# AGENTS.md - Project VRX

This project uses a persistent working-memory protocol because agent sessions
are context-limited and tasks (e.g. S2b+) can exhaust one mid-flight.

Mandatory, before doing anything else:

1. Read `memory/PROTOCOL.md` and follow it.
2. Read `memory/CURRENT_STATE.md`, then `memory/DECISIONS.md`.
3. VERIFY the recorded state against reality: `git log --oneline -3`,
   `git status --short`, and the verification commands listed in
   CURRENT_STATE.md (build + ctest). Reconcile the memory files first if
   reality differs.
4. Resume from the recorded "Next action". Never restart the task, never
   repeat completed work without a concrete reason, never assume an
   operation succeeded without checking its result.

During work: update `memory/CURRENT_STATE.md` at every milestone, red->green
transition, file change, blocker or decision (decisions also go to
`memory/DECISIONS.md`); commit WIP early (`wip:` commits are fine); write a
checkpoint under `memory/checkpoints/` when a milestone completes. Before
context runs low, rewrite CURRENT_STATE.md with the exact next action - do
not wait for exhaustion.

Note for this machine's agent shell: cmake/ctest are not on PATH; use
"C:\Program Files\CMake\bin\cmake.exe" and
"C:\Program Files\CMake\bin\ctest.exe".
