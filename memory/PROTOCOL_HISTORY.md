# PROTOCOL history (Project VRX)

Moved out of PROTOCOL.md 2026-12-19 22:40 (D-MEM-7) so sessions with a small
context window do not pay for it. Read only if you need the why behind a rule.

## Retired mechanism: get_context_status tool
Patched into Unsloth Studio 2026-12-09 (D-MEM-3); broken end-to-end (chat-template
render error, D-MEM-4). Replaced by tools/check_context.py. See decisions/meta.md.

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