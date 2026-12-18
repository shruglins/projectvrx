# Persistent Working Memory Protocol (Project VRX)

Sessions here are context-limited; large tasks (e.g. S2b and later) can exhaust
the context mid-task. The files under memory/ are the authoritative record of
project progress. The conversation is not.

## File roles

| File | Role | Rules |
|---|---|---|
| CURRENT_STATE.md | working set | overwrite in place; <= ~120 lines; always has an exact "Next action" and a copy-pasteable "Handoff prompt" for the next session |
| DECISIONS.md | decision INDEX | index only (file -> ID range -> contents); never rewrite it to hold entries; add an index row only when a new decisions/ file starts |
| decisions/ | decision entries | one file per milestone (meta.md, s2b.md, ...); append-only; one entry per decision (id, date-time, decision, rationale); new decisions go to the CURRENT milestone file |
| checkpoints/ | milestone snapshots | never edit old ones; add new; naming YYYY-MM-DD_HHMM_<task>_<slug>.md (HHMM = 24 h local time from the shell); use the template below |

## Before starting work (every session, and after any compaction)

1. Read this file, then CURRENT_STATE.md, then the DECISIONS.md index - then
   open ONLY the decisions/<milestone>.md file(s) the task cites (v6: never
   read the whole decision history).
2. VERIFY the recorded state against reality - memory can be stale if a
   session died between doing work and updating the files:
   - `git log --oneline -3` and `git status --short`
   - run the verification commands listed in CURRENT_STATE.md (build + tests)
3. Reconcile: if reality differs from CURRENT_STATE.md, fix the file first.
4. Resume from the recorded "Next action".
   - Never restart the whole task just because context was compacted.
   - Never repeat completed work without a concrete reason.
   - Never assume an operation succeeded without checking its result.

## During work - update CURRENT_STATE.md whenever:

- a task is started or completed, or a milestone lands (especially red->green
  on tests);
- a file is created, modified or deleted (list paths; add the commit hash once
  committed);
- a relevant discovery is made, or a blocker is hit;
- an important decision is made (record it in the current
  memory/decisions/<milestone>.md file);
- you are about to start a long-running operation;
- more than one milestone has passed since the last state write.

Keep entries factual, concise and actionable. Do not store reasoning
transcripts. Point at files and commits instead of duplicating their contents.

## Git is the ground truth for content

Commit WIP early and often; `wip:` commits are fine (precedent: f926352).
Git holds the code; memory holds the intent, the findings and the exact next
action. A dirty tree plus an up-to-date CURRENT_STATE.md is a resolvable
state; a dirty tree with no memory is not.

## Context budget - the handoff write (do NOT wait for exhaustion)

A session must always end in a resumable state. Detection, in order of
preference:

- Primary: run `python tools/check_context.py` from the repo root. It reads
  the llama-server API key from `.api_key` (repo root, gitignored) and
  queries `GET http://127.0.0.1:8888/slots`, printing ContextLimit /
  TokensUsed / TokensRemaining / UsagePercent for the live prompt plus a
  65%/80% threshold hint. Call it at session start and before starting any
  long-running or multi-step operation. Record the reported ContextLimit in
  CURRENT_STATE.md once, so token equivalents (e.g. "65% of limit") are
  derivable without re-measuring. The count is prompt tokens only (text):
  always reserve headroom for the reply and any tool results it triggers.
  This replaces the `get_context_status` tool (Studio patch 2026-12-09),
  which errors with "llama-server could not render the chat template" -
  do not waste a call on it (D-MEM-4).
- If the script exits non-zero (stale key, server down): never guess a
  percentage. Treat "more than one milestone since the last CURRENT_STATE.md
  write" or "about to start a long-running operation" as the signal, and/or
  ask the user for the harness's own context reading. When in doubt, write
  now: a handoff write costs a few hundred tokens; a lost session costs the
  whole task.

Thresholds (act on usage_percent when available; thresholds are percentages,
never absolute token counts - limits rot when the model or n_ctx changes):

- 65% soft: stop starting new multi-step operations; do the handoff write
  below.
- 80% hard deadline: after it, only state writes and commits - no new code
  edits.

The handoff write, in order:

1. Finish or safely pause the current operation.
2. Rewrite CURRENT_STATE.md: done / in progress / remaining / exact next
   action / verification commands / open questions.
3. Append any new decisions to the current memory/decisions/<milestone>.md
   file (new index row in DECISIONS.md only when a new milestone file
   starts).
4. If a milestone completed, write a checkpoint file.
5. Update the "Handoff prompt" section of CURRENT_STATE.md (template below).
   This is the LAST action of the session: the next session should be able to
   resume from a single paste.
6. Commit the memory changes (git add memory && git commit).

## Timestamps

- Every date/time recorded in memory files uses "YYYY-MM-DD HH:MM" (24 h,
  local time), taken from the shell (e.g. `echo %date% %time%`). Never invent
  or estimate a timestamp - a fabricated time is worse than none. Git commit
  times remain the authoritative ordering; memory timestamps are for
  readability when several sessions share a day.

## Scratch and hygiene

- Throwaway debug programs (like debug_wheel.c) live in the repo root only
  while active; record them in CURRENT_STATE.md; delete them or move them
  under tools/ when done.
- memory/ is committed to git on purpose. Do not gitignore it.
- The decisions/ files are the live log; DECISIONS.md is their index; at
  milestone end, curate the durable items into the ROADMAP.md decision log
  (that curation is a separate edit).

## Session partitioning and test ownership (v5)

Rules adopted 2026-12-13 (D-BASE-1) after the 4M-token S2c session. The
baseline session A (2026-12-13) is the worked example: keep-or-revert per
WIP file + triage of red tests + green tree, one session, one outcome.

- Slice sizing: one slice = one deliverable that finishes GREEN (build +
  ctest) inside one context window. A slice that cannot finish green in
  one session is too big - split it.
- Decision pass before code: a slice with open design questions starts
  with a no-code pass that settles every DECIDE candidate in one go and
  records it in the current decisions/<milestone>.md file. Cheap in tokens;
  prevents re-litigating mid-implementation. If code cites a D-id missing
  from the decisions log, reconstruct the entry from the code comment and
  mark it RECONSTRUCTED (see D-S2c-4/D-S2c-5).
- Test ownership: any task that changes physics owns updating every test
  its change touches, in the same session, as an exit criterion. Stale
  expectations are updated with measured values + date, never silently
  deleted; bands that depend on tunable parameters are marked for re-pin.
- Test-rigor tiers (simcade): determinism (integer tick, fx32-only, pure
  step function) and fixed-point saturation/overflow checks are
  requirements - keep. Double-precision fp_ref verification is
  one-time/on-demand, not standing maintenance. Hand-computed expected
  values are test-maintenance debt the moment physics changes.
- Exploration budget: if one unknown costs more than ~3-4 build-run-probe
  cycles, stop; write the finding plus a minimal repro into
  CURRENT_STATE.md as an open question and hand off. Probe programs are
  scratch: in tools/ only while active, deleted after use (findings go
  into tests/comments/DECISIONS instead).
- Bounded session-start reads: CURRENT_STATE.md + the active task doc + the
  cited decisions/<milestone>.md file(s) + the verification commands only
  (v6: DECISIONS.md is an index - never read the whole history). Curate
  decisions into ROADMAP.md at milestone end (existing rule) so
  re-derivation cost stays flat.
- WIP commits are small and slice-named ("S2c-1: slip angle + Fy, tests
  red: ..."), so a dead session leaves a self-describing resumable state.

## Task-per-session mode (v7)

When the owner splits a task list into per-session items (first use: S3b,
items S3b-1..S3b-7 in docs/tasks/S3_pc_renderer.md; D-MEM-6), each numbered
item is its own session:

- Scope: exactly one item per session. Do NOT start the next item even if
  context remains and it looks small - leftover work goes into
  CURRENT_STATE.md (open items) and the next handoff prompt.
- A decision pass cited by the item runs first, in the same session,
  no-code (existing v5 rule); its decisions are recorded before the code
  commit.
- The item must leave build + tests green (the verification commands in
  CURRENT_STATE.md) before its commit.
- End-of-session order: (1) one code commit for the item, slice-named
  ("S3b-N: ..."); (2) the standard handoff write - CURRENT_STATE.md next
  action = the NEXT item, decisions appended, checkpoint if a milestone
  closed; (3) handoff prompt scoped to the next item only (template
  below); (4) commit memory/. Then stop.
- The handoff prompt states the scope explicitly ("exactly one task:
  S3b-N"), so a resumed session cannot drift into later items.

## Checkpoint template

```
# Checkpoint - <YYYY-MM-DD HH:MM> - <task> - <slug>

Status: (one line)

## Done
- (bullets; include commit hashes / test counts)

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

Keep it short - the files carry the detail, the prompt only points:

```
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then the memory/DECISIONS.md index + only
   the decisions/ file(s) the task cites.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action". Do not restart the task.
Current task: <one line copied from CURRENT_STATE.md "Active task">
Scope (task-per-session mode, v7; drop this line otherwise): exactly one
task - <id>: <name>. After committing it, do the handoff write for the next
task and stop - do not start later tasks even if context remains.
```

## Revision history

- v7 | 2026-12-18 20:05 | Task-per-session mode (owner request): when a
  task list is split per-session (first use: S3b items S3b-1..7), each
  session does exactly one item, makes one code commit for it, then the
  handoff write scoped to the next item and stops - no drift into later
  items even with context left. Handoff prompt template gains a Scope
  line. (D-MEM-6)
- v6 | 2026-12-17 23:49 | DECISIONS.md split: it is now an index; entries
  live in per-milestone files memory/decisions/{meta,s2b,s2c,s2d,s2e,s3}.md
  (moved verbatim, IDs unchanged, concatenation verified byte-identical);
  sessions open only the milestone files the task cites. Backfilled the v5
  protocol decision (D-MEM-4, 2026-12-17 21:07, RECONSTRUCTED) that session
  14 never logged. (D-MEM-5)
- v5 | 2026-12-13 21:27 | Session partitioning + test ownership: slice
  sizing (green in one context window), decision pass before code, test
  ownership (physics-change tasks update their invalidated tests in-task),
  test-rigor tiers for the simcade, exploration budget (~3-4 probe cycles
  per unknown), bounded session-start reads, slice-named WIP commits.
  Adopted after the 4M-token S2c session; session A baseline is the worked
  example. (D-BASE-1)
- v4 | 2026-12-10 00:54 | Context detection primary source switched to
  `python tools/check_context.py` (llama-server /slots endpoint; Bearer key
  from gitignored .api_key) after the get_context_status tool proved broken
  (chat-template render error, D-MEM-4); event-based fallback and the 65/80
  thresholds unchanged.
- v3 | 2026-12-09 23:20 | Context detection via the get_context_status tool
  when available (record its context_limit in CURRENT_STATE.md), event-based
  fallback otherwise; soft threshold lowered 70% -> 65%, 80% hard deadline
  unchanged; percentages only, never absolute token counts. (D-MEM-3)
- v2 | 2026-12-08 22:03 | Numeric context backstop (~70% start the handoff
  write, 80% hard deadline; event-based triggers when usage is not visible);
  handoff prompt as the final session action; timestamps with time of day
  taken from the shell; checkpoint filenames include HHMM. (D-MEM-2)
- v1 | 2026-12-08 | Initial adoption. (D-MEM-1)