# Persistent Working Memory Protocol (Project VRX)

Sessions here are context-limited; large tasks (e.g. S2b and later) can exhaust
the context mid-task. The files under memory/ are the authoritative record of
project progress. The conversation is not.

## File roles

| File | Role | Rules |
|---|---|---|
| CURRENT_STATE.md | working set | overwrite in place; <= ~120 lines; always has an exact "Next action" |
| DECISIONS.md | decision log | append-only; one entry per decision (id, date, decision, rationale) |
| checkpoints/ | milestone snapshots | never edit old ones; add new; naming YYYY-MM-DD_<task>_<slug>.md; use the template below |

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
- roughly every 25% of context is consumed, even if nothing else changed.

Keep entries factual, concise and actionable. Do not store reasoning
transcripts. Point at files and commits instead of duplicating their contents.

## Git is the ground truth for content

Commit WIP early and often; `wip:` commits are fine (precedent: f926352).
Git holds the code; memory holds the intent, the findings and the exact next
action. A dirty tree plus an up-to-date CURRENT_STATE.md is a resolvable
state; a dirty tree with no memory is not.

## Before context runs low (do NOT wait for exhaustion)

1. Finish or safely pause the current operation.
2. Rewrite CURRENT_STATE.md: done / in progress / remaining / exact next
   action / verification commands / open questions.
3. Append any new decisions to DECISIONS.md.
4. If a milestone completed, write a checkpoint file.

## Scratch and hygiene

- Throwaway debug programs (like debug_wheel.c) live in the repo root only
  while active; record them in CURRENT_STATE.md; delete them or move them
  under tools/ when done.
- memory/ is committed to git on purpose. Do not gitignore it.
- DECISIONS.md is the live log; at milestone end, curate the durable items
  into the ROADMAP.md decision log (that curation is a separate edit).

## Checkpoint template

```
# Checkpoint - <date> - <task> - <slug>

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
