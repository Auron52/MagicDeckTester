#!/usr/bin/env python3
"""E for the BASE arm: map_base = map_v4 with every re-played (moved) cell's record replaced by the base run's. Then
dE_d audit = E(new) - E(base), base part = E(base) - E(v4), paired by EE game. Writes ebase.txt."""
import json, math, os, shutil, subprocess, sys
D = "/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census"
W = "/workspaces/MagicDeckTester/.claude/worktrees/ctrl-keyword-audit"
C = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"
sys.path.insert(0, W + "/scripts")
import control_score as cs  # noqa: E402
P = [sys.executable, W + "/scripts/control_replay.py"]
tmp, mb = D + "/map_base_raw", D + "/map_base"
for d in (tmp, mb):
    os.makedirs(d, exist_ok=True)
    for fn in os.listdir(d):
        if fn.endswith(".jsonl"):
            os.remove(os.path.join(d, fn))
    shutil.copy(D + "/map_v4/freeze.json", d + "/freeze.json")
subprocess.check_call(P + ["ingest", D + "/run_base", "--mapping-dir", tmp, "--allow-stale"])
for fn in os.listdir(D + "/map_v4"):
    if not fn.endswith(".jsonl"):
        continue
    rep = {}
    if os.path.exists(os.path.join(tmp, fn)):
        for l in open(os.path.join(tmp, fn)):
            r = json.loads(l); rep[(r["key"], r["gi"])] = l
    n = 0
    with open(os.path.join(mb, fn), "w") as f:
        for l in open(os.path.join(D + "/map_v4", fn)):
            r = json.loads(l); k = (r["key"], r["gi"])
            if k in rep:
                l = rep[k]; n += 1
            f.write(l)
    print(fn, "replaced", n, "of", len(rep))
SCHED = C + "/logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json"
DECKS = "auras,bruna,alchemist,elves,minotaur,gods,beasts,pd,kittyv3,colossus,knights,whiteknights,snow"
subprocess.check_call(P + ["assemble", "--schedule", SCHED, "--baseline-dir", C + "/logs/control-mode/baseline40-v4",
                           "--decks", DECKS, "--cap", "none", "--ctrl-block", "rule", "--ctrl-attack", "hold",
                           "--games-subset", D + "/subset.json", "--gauntlet-seeds", "6", "--mapping-dir", mb,
                           "--no-without", "--out", D + "/results_base.json", "--allow-stale"])
R = {t: {g["game"]: g for g in json.load(open(D + "/results_%s.json" % t))["games"]} for t in ("v4", "base", "new")}
def ms(xs):
    n = len(xs); m = sum(xs) / n
    return m, math.sqrt(sum((x - m) ** 2 for x in xs) / (n - 1) / n)
out = []
for form in ("chain", "prefix"):
    sc = {t: {g: cs.score_game(R[t][g], 12, form)["per_deck"] for g in R[t]} for t in R}
    games = sorted(set(sc["v4"]) & set(sc["base"]) & set(sc["new"]))
    out.append("E %s form: dE_d audit = new - base, base part = base - v4 (se over %d EE games)" % (form, len(games)))
    for d in DECKS.split(","):
        a = ms([sc["new"][g][d] - sc["base"][g][d] for g in games])
        b = ms([sc["base"][g][d] - sc["v4"][g][d] for g in games])
        if abs(a[0]) + abs(b[0]) + a[1] + b[1] > 0:
            out.append("  %-13s audit %+.4f (se %.4f)   base %+.4f (se %.4f)" % ((d,) + a + b))
print("\n".join(out))
open(D + "/ebase.txt", "w").write("\n".join(out) + "\n")
