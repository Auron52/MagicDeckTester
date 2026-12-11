#!/usr/bin/env python3
"""Replay the Donate s650004 upkeep payment and its real turn-five kill.

The age-one Illusions asks for {2}. Paying with Dimir Aqueduct alone preserves
the Island for Donate after the upkeep float expires. The old allocation tapped
both lands and hid every same-turn Donate plan.
"""

import json
import os
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = os.environ.get("MTG_BIN", str(ROOT / "build/Release/mtg"))
PREFIX = "1,9,1,0,-1,-1,16,5,2,1,0,4,2,-1,-1,27,0,-1,-1,61,-1,-1,1"


def replay(suffix="", exact=True):
    env = os.environ.copy()
    env["MTG_UPKEEP_KAROO_EXACT"] = "1" if exact else "0"
    picks = PREFIX + ("," + suffix if suffix else "")
    cmd = [BIN, "decks/Donate/Donate.cod", "--profile", "decks/Donate/Donate.profile.json",
           "--claude-play", "--seed", "650004", "--max-turns", "8", "--reveal", "6",
           "--choices", picks]
    run = subprocess.run(cmd, cwd=ROOT, env=env, capture_output=True, text=True, check=False)
    frames = re.findall(r"<<<CLAUDE_DECISION>>>\s*(\{.*?\})\s*<<<END_DECISION>>>",
                        run.stdout, re.S)
    results = re.findall(r"<<<CLAUDE_RESULT>>>\s*(\{.*?\})\s*<<<END_RESULT>>>",
                         run.stdout, re.S)
    return run, json.loads(frames[-1]) if frames else None, json.loads(results[-1]) if results else None


def main():
    old, old_frame, _ = replay(exact=False)
    new, frame, _ = replay()
    assert old.returncode == new.returncode == 70, (old.stderr, new.stderr)
    assert old_frame["type"] == frame["type"] == "main_phase"
    assert old_frame["turn"] == frame["turn"] == 5
    assert not any("Donate" in p["summary"] for p in old_frame["plans"])
    assert any(p["index"] == 23 and "Donate" in p["summary"]
               and p.get("fetch_target") == "Island" for p in frame["plans"])

    finished, _, result = replay("23,0,3,-1,-1")
    assert finished.returncode == 0, finished.stderr
    assert result and result["won"] and result["win_turn"] == 5, result
    assert any("opponent loses 20 life" in e["text"] for e in result["events"]), result
    print("PASS: Donate s650004 pays upkeep with Aqueduct alone and donates Illusions for T5 win")


if __name__ == "__main__":
    main()
