# Persistent Working Memory Protocol (Project VRX) - v8

Sessions are stateless and may be a small-context local model or Claude.
The files under memory/ are the authoritative record; the conversation is
not. Why each rule exists / revision history: memory/PROTOCOL_HISTORY.md
(read only if you need it).

## File roles

| File | Role | Rules |
|---|---|---|
| CURRENT_STATE.md | working set | overwrite in place; <= ~80 lines; exact "Next action" + copy-pasteable "Handoff prompt"; no narrative history |
| DECISIONS.md | decision INDEX | index only (file -> ID range -> contents); add a row only when a new decisions/ file starts |
| decisions/ | decision entries | one file per milestone; append-only; entry = id, date-time, `by:`, decision, rationale; new decisions go to the CURRENT milestone file |
| checkpoints/ | milestone snapshots + archives | never edit old ones; naming YYYY-MM-DD_HHMM_<task>_<slug>.md; template below |
| PROTOCOL_HISTORY.md | revision history | not read at session start |

## Before starting work (every session, and after any compaction)

1. Read this file, then CURRENT_STATE.md, then the DECISIONS.md index, then
   ONLY the decisions/<milestone>.md file(s) the task cites.
2. VERIFY recorded state against reality: `git log --oneline -3`,
   `git status --short`, and the verification commands in CURRENT_STATE.md.
   If you cannot run them, say so; never report unverified results as green.
3. Reconcile: if reality differs from CURRENT_STATE.md, fix the file first.
4. Resume from "Next action". Never restart the task, never repeat completed
   work without a concrete reason, never assume an operation succeeded
   without checking its result.

## During work - update CURRENT_STATE.md whenever

a task starts or completes; a milestone lands (esp. red->green); files are
created/modified/deleted (list paths, add the commit hash once committed); a
relevant discovery or blocker appears; an important decision is made (record
it in the current decisions/<milestone>.md); you are about to start a
long-running operation; more than one milestone passed since the last write.
Keep entries factual and short; point at files and commits instead of
duplicating their contents. No reasoning transcripts, no per-item history -
finished-item narrative belongs in a checkpoint.

## Git is the ground truth for content

Commit WIP early; `wip:` commits are fine. A dirty tree plus an up-to-date
CURRENT_STATE.md is a resolvable state; a dirty tree with no memory is not.
WIP commits are small and slice-named ("S2c-1: ...").

## Timestamps and authorship

"YYYY-MM-DD HH:MM" (24 h local) from the shell or harness clock; never
invented. Decisions, checkpoints and the CURRENT_STATE header carry
`by: <local | claude>` so the next agent knows who made which call.

## Context budget (SMALL-CONTEXT profile only)

Local agents: if `python tools/check_context.py` works (reads gitignored
`.api_key`, queries llama-server /slots), call it at session start and before
long operations; record the ContextLimit in CURRENT_STATE.md once.
- 65% soft: stop new multi-step operations; do the handoff write.
- 80% hard: only state writes and commits, no code edits.
If the script exits non-zero (server down, stale key): never guess a
percentage; treat "more than one milestone since the last state write" or
"about to start a long operation" as the signal. Percentages only, never
absolute token counts. Claude (large context): skip this section.

### The handoff write, in order
1. Finish or safely pause the current operation.
2. Rewrite CURRENT_STATE.md: in progress / exact next action / verification /
   open questions.
3. Append new decisions to the current decisions/<milestone>.md.
4. If a milestone completed, write a checkpoint.
5. Update the "Handoff prompt" in CURRENT_STATE.md - the LAST action.
6. Commit memory/ (`git add memory && git commit`). If you cannot run git,
   say so in the handoff and list the uncommitted files.

## Scratch and hygiene

- Throwaway debug programs live under tools/ only while active; findings go
  into tests/comments/decisions, then delete the probe.
- memory/ is committed on purpose; never gitignore it.
- At milestone end, curate durable decisions into the ROADMAP.md decision
  log (separate edit).

## Session partitioning and test ownership

- Slice sizing: one slice = one deliverable that finishes GREEN (build +
  ctest) inside one session. If it cannot, split it.
- Decision pass before code: a slice with open design questions starts with a
  no-code pass that settles every DECIDE candidate and records it in the
  current decisions file. If code cites a D-id missing from the log,
  reconstruct it and mark it RECONSTRUCTED.
- Test ownership: a task that changes physics updates every test it touches,
  in the same session. Stale expectations are updated with measured values +
  date, never silently deleted; tunable-parameter bands are marked for re-pin.
- Test-rigor tiers: determinism (integer tick, fx32-only, pure step) and
  fixed-point saturation checks are requirements; double-precision fp_ref
  checks are one-time/on-demand; hand-computed expectations are maintenance
  debt.
- Exploration budget: if one unknown costs more than ~3-4 build-run-probe
  cycles, stop; write the finding + minimal repro into CURRENT_STATE.md as an
  open question and hand off.
- Bounded session-start reads: CURRENT_STATE + active task doc + cited
  decisions file(s) + verification commands. Never read the whole history.

## Task-per-session mode (when the owner splits a task list)

Each numbered item (e.g. S3b-N in docs/tasks/S3_pc_renderer.md) is its own
session:
- Exactly one item per session. Do NOT start the next one even with context
  left; leftovers go into CURRENT_STATE.md and the next handoff prompt.
- A cited decision pass runs first, no code, recorded before the code commit.
- The item leaves build + tests green before its commit.
- End order: (1) one code commit "S3b-N: ..."; (2) handoff write with next
  action = the NEXT item; (3) handoff prompt scoped to the next item only;
  (4) commit memory/. Then stop.
- Claude may take more than one item per session only if the owner says so.

## Checkpoint template

```
# Checkpoint - <YYYY-MM-DD HH:MM> - <task> - <slug>   (by: local | claude)

Status: (one line)

## Done
- (bullets; commit hashes / test counts)

## In progress
- (bullets)

## Next action
(exact: one command, one edit, or one test)

## Open questions / blockers
-

## Verify
(commands + expected output)
```

## Handoff prompt template

```
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then the memory/DECISIONS.md index + only
   the decisions/ file(s) the task cites.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action". Do not restart the task.
Current task: <one line copied from CURRENT_STATE.md "Active task">
Scope (task-per-session mode; drop this line otherwise): exactly one task -
<id>: <name>. After committing it, do the handoff write for the next task and
stop.
```
