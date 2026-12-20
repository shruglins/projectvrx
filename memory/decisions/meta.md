## Meta

- D-MEM-1 | 2026-12-08 | Adopt the persistent working memory protocol
  (memory/PROTOCOL.md): CURRENT_STATE.md overwritten in place, DECISIONS.md
  append-only, checkpoints per milestone, verify-before-resume on every
  session start, WIP commits as the content ground truth.
  Rationale: S2b exhausted a session's context mid-task; the repo was left
  dirty with no record of intent. memory/ is committed to git on purpose.
- D-MEM-2 | 2026-12-08 22:03 | Protocol v2: (a) numeric context backstop -
  start the handoff write at ~70% reported usage, 80% hard deadline (no code
  edits after it); when usage is not visible, event-based triggers stay
  primary and percentages are never guessed; (b) the last action of a session
  is updating the "Handoff prompt" section of CURRENT_STATE.md and committing
  memory/; (c) memory timestamps use "YYYY-MM-DD HH:MM" taken from the shell
  (never fabricated); checkpoint filenames include HHMM. Rationale: v1 was
  proven in a fresh session; user reported same-day multi-session ambiguity.
  75% judged slightly late - compaction + final ops need headroom, hence
  70/80 two-stage.
- D-MEM-3 | 2026-12-09 23:20 | Protocol v3 context detection: the
  get_context_status tool (patched into the local Unsloth Studio backend
  2026-12-09; backup llama_cpp.py.bak-20261209; re-apply script
  patch_context_tool.py, untracked) is the primary usage source - call it at
  session start and before long operations, and record its context_limit in
  CURRENT_STATE.md once measured. When the tool is unavailable or errors, the
  v2 event-based triggers stay primary and percentages are never guessed.
  Soft threshold 70% -> 65% (owner instruction); 80% hard deadline unchanged.
  Thresholds remain percentages, not absolute token counts. Rationale: the
  model cannot self-measure without the tool (an env probe found no harness
  metadata in the shell), the tool needs a Studio restart to go live, and an
  absolute stop point (e.g. "65k tokens") is ~99% of a 65536 limit - far too
  late; percentages survive model/n_ctx changes.
- D-MEM-4 | 2026-12-10 00:54 | Protocol v4 context detection: primary source
  is `python tools/check_context.py` - it queries the local llama-server
  `GET /slots` (Bearer key from gitignored `.api_key` at the repo root;
  unsloth-studio regenerates the key under %USERPROFILE%\.unsloth\studio\auth\
  - update .api_key if it changes) and reports n_ctx / n_prompt_tokens /
  usage percent plus 65/80 threshold hints. The get_context_status tool is
  demoted to unused: despite the 2026-12-09 Studio patch it errors with
  "llama-server could not render the chat template". Event-based fallback
  and thresholds unchanged. Rationale: the tool is broken end-to-end, while
  /slots is the server's own live accounting - no Studio internals to patch,
  verified working against the owner's manual measurement (ContextLimit
  113152; 12914 used / 11.41% at switch time). Caveat: n_prompt_tokens is
  the current prompt only - keep reserving headroom for the reply and tool
  results; on multi-slot servers the script picks the slot with the most
  prompt tokens.
- D-MEM-4 | 2026-12-17 21:07 | Session-context budget (v5):
  CURRENT_STATE.md slimmed to essentials with full history in
  memory/checkpoints/; bounded reads (task doc + cited decisions
  only); DECISIONS.md curated into ROADMAP.md at milestone end.
  Rationale: context exhaustion killed session 13 mid-S2e; a session
  must not need the whole log to resume one slice. Owner-requested.
  [RECONSTRUCTED 2026-12-17 23:49 during the D-MEM-5 split: session 14
  recorded this in CURRENT_STATE.md but never appended it here. ID
  duplicate of the v4 entry above - same pattern as the D-S2b-4 /
  D-S2e-3 duplicates; cite with context.]
- D-MEM-5 | 2026-12-17 23:49 | DECISIONS.md split into an index plus
  per-milestone files under memory/decisions/ (meta, s2b, s2c, s2d,
  s2e, s3); PROTOCOL.md v6. Entries moved verbatim (concatenation
  verified byte-identical); all IDs unchanged; new decisions append to
  the current milestone file. Rationale: the log reached 63 KB (~15k
  tokens) and PROTOCOL v5's bounded-reads rule still had every session
  read the whole file. Owner-requested.
- D-MEM-6 | 2026-12-18 20:05 | Task-per-session mode, PROTOCOL v7: for
  task lists the owner splits per-session (first use: S3b S3b-1..7 in
  docs/tasks/S3_pc_renderer.md), each session does exactly one item,
  commits it once (code commit named "S3b-N: ..."), then the standard
  handoff write scoped to the next item, then stops - the next item is
  never started in the same session, even with context left. Rationale:
  the owner wants one commit + one session stop per task so each task is
  a small verifiable step; the scoped handoff prompt is the enforcement
  point. Owner-requested.

- D-MEM-7 | 2026-12-19 22:40 | by: claude | Dual-agent restructure (PROTOCOL
  v8): AGENTS.md is the single entry point (CLAUDE.md imports it) and defines
  two profiles - SMALL-CONTEXT (local llama-server model: bounded reads,
  task-per-session, 65/80 thresholds when check_context.py works) and
  LARGE-CONTEXT (Claude: wider reads, no context thresholds, must state what
  it could not verify). PROTOCOL.md trimmed; revision history and the retired
  get_context_status rationale moved to memory/PROTOCOL_HISTORY.md.
  CURRENT_STATE.md slimmed to working state (S3b narrative archived verbatim
  in checkpoints/2026-12-19_2240_s3b_history_archive.md) and its corrupted
  tail (stale S3b-7 next-action fragment) removed. Entries gain a `by:` tag.
  Rationale: the same repo is now worked on by a small-context local model
  and by Claude; memory files were tuned to one setup and CURRENT_STATE had
  grown past its size rule and been corrupted. Owner-requested.

- D-MEM-8 | 2026-12-20 00:33 | by: owner | Branch names must describe the work; generated
  names are not used, even when a tool assigns one. Rationale: the owner could
  not tell from "claude/project-thread-kiummm" what the branch held. Rule
  added to AGENTS.md "Always".
- D-MEM-9 | 2026-12-20 13:15 | Driven test runs do one lap instead of three
  (owner, 2026-12-20; by: claude). VRX_DETERMINISM_LAPS is 1; the state and HUD
  hashes were re-pinned for the shorter run, the simulation is unchanged.
  Figures recorded for S4-3..S4-8 come from three-lap runs.
