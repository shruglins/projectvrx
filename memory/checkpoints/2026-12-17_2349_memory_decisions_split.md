# Checkpoint - 2026-12-17 23:49 - memory - decisions-split

Status: DECISIONS.md split into index + per-milestone files; PROTOCOL v6;
all references updated; committed as part of the memory/ housekeeping.

## Done
- memory/DECISIONS.md (1021 lines / 63.4 KB) split into
  memory/decisions/{meta,s2b,s2c,s2d,s2e,s3}.md - entries moved
  VERBATIM via a line-sliced script; concatenation of the six files
  verified byte-identical to the original lines 7-1021. All IDs
  unchanged.
- DECISIONS.md rewritten as a slim index (file -> ID range -> contents;
  append/curation rules; duplicate-ID notes for D-S2b-4 and the
  reconstructed D-MEM-4).
- D-MEM-4 (v5, session-context budget, 2026-12-17 21:07) backfilled
  into decisions/meta.md marked RECONSTRUCTED - session 14 recorded it
  in CURRENT_STATE.md but never appended it to the log.
- D-MEM-5 added (this split). PROTOCOL.md v6 (file roles, session-start
  reads, handoff steps, handoff template, revision history).
- References updated: AGENTS.md, memory/README.md, ROADMAP.md (x2),
  docs/tasks/S2_vehicle_sim.md (x2), docs/tasks/S3_pc_renderer.md,
  memory/CURRENT_STATE.md (reads, handoff prompt, tree note).
- Old checkpoints deliberately NOT edited (PROTOCOL: never edit old
  ones); their pre-split DECISIONS.md references resolve via the index.

## In progress
- (none)

## Next action
None for this task - S3a next action lives in CURRENT_STATE.md
(confirm the uncommitted option-B present-step fix with the owner,
verify, record D-S3-11, finish the runtime checklist).

## Open questions / blockers
- platforms/pc/pc_render.c carries an UNCOMMITTED option-B candidate
  fix (comment cites D-S3-11, not yet logged, not verified). Left
  untouched by this task; flagged in CURRENT_STATE (TREE NOTE).

## Verify
- ls memory/decisions/ -> meta.md s2b.md s2c.md s2d.md s2e.md s3.md
- grep -rn "memory/DECISIONS.md D-" (outside memory/checkpoints/) -> no
  hits; remaining hits are historical checkpoint records only.
- git show --stat <this commit> -> memory/ + AGENTS.md + ROADMAP.md +
  docs/tasks/{S2_vehicle_sim,S3_pc_renderer}.md; pc_render.c NOT in it.