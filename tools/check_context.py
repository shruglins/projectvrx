#!/usr/bin/env python3
r"""Report live context usage of the local llama-server (Project VRX).

Primary context-usage source per memory/PROTOCOL.md v4 (D-MEM-4):
queries GET http://127.0.0.1:8888/slots with the Bearer API key read from
`.api_key` at the repo root (gitignored; unsloth-studio regenerates it under
%USERPROFILE%\.unsloth\studio\auth\ - update this file if it changes).

Prints:
    ContextLimit=<n_ctx> TokensUsed=<n_prompt_tokens> TokensRemaining=<diff> UsagePercent=<pct>
plus a threshold hint line (65% soft / 80% hard per PROTOCOL.md).

Exit codes: 0 ok, 1 server/key problem, 2 key file missing.
Replaces the get_context_status tool, which fails with "llama-server could
not render the chat template".
"""
import json
import os
import sys
import urllib.error
import urllib.request

URL = "http://127.0.0.1:8888/slots"
SOFT_PCT = 65.0   # start the handoff write (PROTOCOL.md v4)
HARD_PCT = 80.0   # state writes and commits only


def find_key_file():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for cand in (os.path.join(root, ".api_key"), ".api_key"):
        if os.path.isfile(cand):
            return cand
    return None


def main():
    key_path = find_key_file()
    if key_path is None:
        print("ERROR: .api_key not found (repo root). Ask the owner for the "
              "llama-server API key and save it to .api_key.", file=sys.stderr)
        return 2
    with open(key_path, encoding="utf-8") as f:
        key = f.read().strip()

    req = urllib.request.Request(URL, headers={"Authorization": "Bearer " + key})
    try:
        with urllib.request.urlopen(req, timeout=10) as r:
            data = json.load(r)
    except urllib.error.HTTPError as e:
        print(f"ERROR: HTTP {e.code} from {URL} - API key stale? "
              f"Update .api_key (see docstring).", file=sys.stderr)
        return 1
    except Exception as e:
        print(f"ERROR: cannot reach {URL}: {e}", file=sys.stderr)
        return 1

    slots = data if isinstance(data, list) else [data]
    # parallel may be >1; the active prompt lives in the slot with the most tokens
    slot = max(slots, key=lambda s: s.get("n_prompt_tokens") or 0)
    used, limit = slot.get("n_prompt_tokens"), slot.get("n_ctx")
    if used is None or not limit:
        print(f"ERROR: unexpected /slots payload: {json.dumps(data)[:500]}",
              file=sys.stderr)
        return 1

    pct = used / limit * 100.0
    print(f"ContextLimit={limit} TokensUsed={used} "
          f"TokensRemaining={limit - used} UsagePercent={pct:.2f}")
    if pct >= HARD_PCT:
        print(f"HARD DEADLINE (>={HARD_PCT:.0f}%): state writes and commits "
              "only - no new code edits.", file=sys.stderr)
    elif pct >= SOFT_PCT:
        print(f"SOFT THRESHOLD (>={SOFT_PCT:.0f}%): do the handoff write now.",
              file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
