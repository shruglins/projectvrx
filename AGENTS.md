# AGENTS.md - Project VRX

Entry point for every AI agent (local model or Claude). `CLAUDE.md` just
imports this file. Agent sessions here are stateless: the files under
`memory/` are the authoritative record of progress, the conversation is not.

## Every session, before anything else (all agents)

1. Read `memory/PROTOCOL.md` and follow it.
2. Read `memory/CURRENT_STATE.md`, then the `memory/DECISIONS.md` index,
   then only the `memory/decisions/<milestone>.md` files the task cites.
3. VERIFY recorded state against reality: `git log --oneline -3`,
   `git status --short`, and the verification commands in CURRENT_STATE.md
   (build + ctest). If you cannot run them (no shell on the owner's
   machine), say so and do not claim anything is green. If reality differs
   from the memory files, reconcile the files first.
4. Resume from the recorded "Next action". Never restart the task, never
   repeat completed work without a concrete reason, never assume an
   operation succeeded without checking its result.
5. Do not start a task without an owner directive when CURRENT_STATE says
   "NO ACTIVE TASK".

## Pick your profile

Which one applies is stated in CURRENT_STATE.md "Last session by" or by the
owner. When unsure, use SMALL-CONTEXT.

### SMALL-CONTEXT (local llama-server model, ~100k token window)
- Strict bounded reads: CURRENT_STATE + the active task doc + only the
  cited decisions file(s). Never read whole histories.
- Task-per-session (PROTOCOL "Task-per-session mode"): exactly one numbered
  item, one code commit, handoff write, stop.
- Context budget: if `python tools/check_context.py` works, obey the 65%
  soft / 80% hard thresholds; if it errors (server down), use the
  event-based triggers in PROTOCOL. Never guess a percentage.
- Update CURRENT_STATE.md at every milestone and red->green transition.

### LARGE-CONTEXT (Claude)
- You may read more than the bounded set when it helps (task docs, source,
  the relevant decisions file in full), but still never load the whole
  decision history.
- Context thresholds do not apply and `tools/check_context.py` is not
  reachable - skip it.
- Slices may span several numbered items ONLY if the owner says so; the
  default is still one item, finished green, with a handoff write. A
  decision pass (no code) still comes before code when a slice has open
  design questions.
- You may not be able to run the build (the toolchain lives on the owner's
  Windows machine). Then state exactly what was and was not verified and
  leave the build+ctest run as the first line of "Next action" for the
  owner or the local agent.
- Tag your entries: `by: claude` in decisions, checkpoints and the
  CURRENT_STATE header.

## Always

- Commit WIP early (`wip:` is fine); code commits are slice-named
  ("S3b-N: ..."). End a session with the handoff write: update the
  "Handoff prompt" in CURRENT_STATE.md and commit `memory/`.
- Branch names describe the work (for example `s5-scope-docs`), never a
  generated name such as `claude/project-thread-kiummm`. If a tool assigns
  one, use a descriptive name instead (owner rule, D-MEM-8).
- Timestamps in memory files: "YYYY-MM-DD HH:MM" (24 h local), taken from
  the shell or the harness clock, never invented.
- One writer at a time: if CURRENT_STATE.md says "Working tree: dirty" with
  a "Last session by" other than you, reconcile (git diff) before editing.
- Never read, print or commit `.api_key`.
- Driven test runs of the game (PC or Saturn) do one lap, not several (owner
  rule, D-MEM-9).
- Owner-run checks (keyboard/drive checks of build/vrx.exe) are the owner's;
  agents never retry keyboard injection.

## This machine (Windows, owner's PC)

cmake/ctest are not on PATH; use "C:\Program Files\CMake\bin\cmake.exe" and
"C:\Program Files\CMake\bin\ctest.exe". Full build/verify commands are in
CURRENT_STATE.md "Verification commands".
