# Persistent Working Memory Protocol (Project VRX)

Sessions here are context-limited; large tasks (e.g. S2b and later) can exhaust
the context mid-task. The files under memory/ are the authoritative record of
project progress. The conversation is not.

## File roles

| File | Role | Rules |
|---|---|---|
| CURRENT_STATE.md | working set | overwrite in place; <= ~120 lines; always has an exact "Next action" and a copy-pasteable "Handoff prompt" for the next session |
| DECISIONS.md | decision log | append-only; one entry per decision (id, date-time, decision, rationale) |
| checkpoints/ | milestone snapshots | never edit old ones; add new; naming YYYY-MM-DD_HHMM_<task>_<slug>.md (HHMM = 24 h local time from the shell); use the template below |

## Before starting work (every session, and after any compaction)

1. Read this file, then CURRENT_STATE.md, then DECISIONS.md.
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
- an important decision is made (record it in DECISIONS.md as well);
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
3. Append any new decisions to DECISIONS.md.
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
- DECISIONS.md is the live log; at milestone end, curate the durable items
  into the ROADMAP.md decision log (that curation is a separate edit).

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
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. Resume from the recorded "Next action". Do not restart the task.
Current task: <one line copied from CURRENT_STATE.md "Active task">
```

## Revision history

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
