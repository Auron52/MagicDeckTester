#!/usr/bin/env python3
"""The user's seed 8 Chance Encounter win must expose its luck counters on the wire."""
import json
import re
from pathlib import Path

import viewer_protocol_check as protocol


def main():
    path = "references/Coin_Flip/claude_s8_gi7.json"
    reference = json.loads(Path(path).read_text())
    event = next(e["text"] for e in reference["final_events"]
                 if e["text"].startswith("Chance Encounter:"))
    expected = int(re.search(r"(\d+) luck counters", event).group(1))
    collected = {}
    ok, kind, detail = protocol.check_reference(path, collect=collected)
    assert ok and kind in ("ok", "repaired"), (kind, detail)
    frame = collected["frames"][-1]
    picks = collected["resolved"][:frame["prefix_len"]]
    rc, output = protocol.replay(collected["deck"], collected["prof"], collected["seed"],
                                 collected["gi"], picks, collected["force"],
                                 collected["side"], collected["mt"], collected["valve"])
    match = protocol.DEC_RE.search(output)
    assert rc == 70 and match, output[-1000:]
    decision = json.loads(match.group(1))
    chance = next(p for p in decision["me"]["battlefield"] if p["name"] == "Chance Encounter")
    luck = next((c for c in chance.get("counters", []) if c["kind"] == "luck"), None)
    assert luck and luck["label"] == "luck" and luck["count"] == expected, (expected, chance)
    print(f"Coin Flip seed 8: {expected} luck counters displayed; recorded win reproduced")


if __name__ == "__main__":
    main()
