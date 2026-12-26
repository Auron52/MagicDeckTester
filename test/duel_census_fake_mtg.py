#!/usr/bin/env python3
"""A FAKE engine for test/duel_census_test.py's resume test: `mtg --batch M ... [--resume]`. Plays every job of the
manifest as an instant duel (one valid [duel] line + three traces per job), banks each finished job in
<game-log-dir>/fake.partial, and on --resume skips the banked ones (printing nothing for them, as mtg does).
FAKE_KILL_AFTER=N: SIGTERM itself after N new games (a preemption). FAKE_DOUBLE=1: print the last game's line, then
die before banking it (the replay-duplicate window)."""
import json
import os
import signal
import sys

a = sys.argv[1:]
opt = {a[i]: a[i + 1] for i in range(len(a) - 1) if a[i].startswith("--") and not a[i + 1].startswith("--")}
manifest = json.load(open(opt["--batch"]))
logs, trace = opt["--game-log-dir"], opt["--game-trace-dir"]
bank = os.path.join(logs, "fake.partial")
done = set(open(bank).read().split()) if "--resume" in a and os.path.exists(bank) else set()
kill_after = int(os.environ.get("FAKE_KILL_AFTER", "0"))
played = 0
for j in manifest["jobs"]:
    if j["name"] in done:
        continue
    a_seed, b_seed, gi = j["seed"], j["duel"]["seed"], j["game_index"]
    a_play = int(a_seed % 2 == 0)
    parity = "forced" if a_seed % 2 == b_seed % 2 else "ok"
    sys.stderr.write(f"[duel] job={j['name']} gi={gi} a_seed={a_seed} b_seed={b_seed} a_play={a_play} parity={parity} "
                     f"winner=A round=5 a_life=1 b_life=0 a_digest=d{gi} b_digest=e{gi} msgs=1 blocks=0 units=1 "
                     f"a_cpu_ms=10 b_cpu_ms=20 a_rdigest=r b_rdigest=s\n")
    sys.stderr.flush()
    stem = os.path.join(trace, f"{j['name']}_gi{gi}")
    for side in ("A", "B"):
        open(f"{stem}_{side}.json", "w").write("{}")
    open(f"{stem}_duel.json", "w").write(json.dumps({
        "job": j["name"], "gi": gi, "result": {"winner": "A"},
        "sides": {"A": {"seed": a_seed, "onPlay": a_seed % 2 == 0}, "B": {"seed": b_seed, "onPlay": a_seed % 2 != 0}},
        "steps": []}))
    played += 1
    if kill_after and played == kill_after and os.environ.get("FAKE_DOUBLE") == "1":
        os.kill(os.getpid(), signal.SIGTERM)      # printed, NOT banked: the resume replays it
    with open(bank, "a") as f:
        f.write(j["name"] + "\n")
    if kill_after and played == kill_after:
        os.kill(os.getpid(), signal.SIGTERM)
sys.exit(0)
