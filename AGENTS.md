# AGENTS.md - Project VRX

This project uses a persistent working-memory protocol because agent sessions
are context-limited and tasks (e.g. S2b+) can exhaust one mid-flight.

Mandatory, before doing anything else:

1. Read `memory/PROTOCOL.md` and follow it.
2. Read `memory/CURRENT_STATE.md`, then `memory/DECISIONS.md` (index),
   then only the `memory/decisions/<milestone>.md` files the task cites.
3. VERIFY the recorded state against reality: `git log --oneline -3`,
   `git status --short`, and the verification commands listed in
   CURRENT_STATE.md (build + ctest). Reconcile the memory files first if
   reality differs.
4. Resume from the recorded "Next action". Never restart the task, never
   repeat completed work without a concrete reason, never assume an
   operation succeeded without checking its result.

During work: update `memory/CURRENT_STATE.md` at every milestone, red->green
transition, file change, blocker or decision (decisions also go to the
current `memory/decisions/<milestone>.md` file; `memory/DECISIONS.md` is
the index); commit WIP early (`wip:` commits are fine); write a
checkpoint under `memory/checkpoints/` when a milestone completes. Before
context runs low (65% soft threshold, 80% hard deadline for code edits;
detect usage via `python tools/check_context.py` (llama-server /slots; the
get_context_status tool is broken - chat-template render error), per
memory/PROTOCOL.md v4), rewrite CURRENT_STATE.md with the exact next
action - do not wait for exhaustion. The LAST action of a session is to
update the "Handoff prompt" section of CURRENT_STATE.md and commit `memory/`,
so the next session resumes from a single paste.

Timestamps in memory files: "YYYY-MM-DD HH:MM" (24 h local) taken from the
shell, never invented.

Note for this machine's agent shell: cmake/ctest are not on PATH; use
"C:\Program Files\CMake\bin\cmake.exe" and
"C:\Program Files\CMake\bin\ctest.exe".
