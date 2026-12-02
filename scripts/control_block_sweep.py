#!/usr/bin/env python3
"""Control-mode BLOCKING: the clairvoyant block sweep and the blocking arms (docs/design/control-scoring-mode.md 5.6.1).

For each cell (a gauntlet deck, a baseline game gi, an injected schedule that holds `body` effects), plays:
  none      ctrl_block none: our bodies are on the battlefield but never block (the unblocked reference);
  rule      ctrl_block rule, ctrl_attack hold: the non-clairvoyant rule, the attacker's Q10 (b) hold-back;
  rule_all  ctrl_block rule, ctrl_attack all: the same, the attacker swings with everything (Q10 (a), upper bound);
  clair     the CLAIRVOYANT scored block (Q3/Q8): starting from `rule`, round by round, every candidate declaration of
            that round's first combat (a `block:R:i` pin; the engine's [ctrl-inject] "block" line gives the count) is
            played, and the one that delays the gauntlet's kill most is kept (a tie keeps the rule's). Later rounds are
            then swept on the kept line. Waves are rounds: round R+1's candidates exist only once round R is decided
            (a genuine data dependency), and each wave pools every cell into ONE batch.

    python3 scripts/control_block_sweep.py cells.json OUTDIR [--baseline-dir D] [--threads N] [--bin build/Release/mtg]

cells.json: [{"deck": "<gauntlet key>", "gi": <int>, "spec": "<ctrl_inject spec>", "tag": "<free text>"}, ...]
Writes OUTDIR/sweep.json (per cell: k per arm, the clairvoyant pins, candidates per round) and prints a summary.
A kill round is the .wins turn (1..15); no kill by 15 counts as 16 (W_UNWON) in the shifts.
"""
import argparse
import json
import os
import subprocess
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import control_gauntlet as cg  # noqa: E402
import control_replay as cr  # noqa: E402

UNWON = cr.W_UNWON


def kval(wt):
    k = cg.kill_round(wt, cr.MAP_H)
    return UNWON if k is None else k


def base_job(cell, table, entries, name, block, attack, spec):
    gi = cell["gi"]
    j = {"name": name, "deck": entries[cell["deck"]]["deck"], "profile": entries[cell["deck"]]["profile"],
         "games": 1, "seed": table["stamp"]["seed_base"] + gi, "game_index": gi,
         "budget_ms": table["stamp"]["budget_ms"], "max_turns": cr.MAP_H, "ctrl_inject": spec, "ctrl_block": block}
    if block != "none":
        j["ctrl_attack"] = attack
    # The candidate list (count / total / chosen on every [ctrl-inject] block line) is built only on request: a
    # replay that is not a sweep never enumerates (pure: the game played is the same either way).
    j["ctrl_block_enum"] = True
    return j


def run_batch(jobs, d, binary, threads):
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "manifest.json"), "w") as f:
        json.dump({"jobs": jobs}, f, indent=1)
    with open(os.path.join(d, "batch.out"), "w") as out, open(os.path.join(d, "batch.err"), "w") as err:
        rc = subprocess.call([binary, "--batch", os.path.join(d, "manifest.json"), "--threads", str(threads),
                              "--game-log-dir", d], stdout=out, stderr=err, cwd=ROOT)
    if rc != 0:
        raise SystemExit("batch failed (rc %d): %s" % (rc, d))
    blocks = defaultdict(list)
    with open(os.path.join(d, "batch.err"), errors="replace") as f:
        for line in f:
            if line.startswith("[ctrl-inject] "):
                r = json.loads(line[14:])
                if r.get("phase") == "block":
                    blocks[r["job"]].append(r)
    res = {}
    for j in jobs:
        w = cg.read_wins(os.path.join(d, j["name"] + ".wins"))
        wt = w[j["game_index"]][0]
        res[j["name"]] = {"k": kval(wt), "wt": wt, "blocks": blocks.get(j["name"], [])}
    return res


def first_block_per_round(blocks):
    out = {}
    for r in blocks:
        out.setdefault(r["round"], r)
    return out


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("cells")
    p.add_argument("outdir")
    p.add_argument("--baseline-dir", default=cr.BASELINE40)
    p.add_argument("--threads", type=int, default=len(os.sched_getaffinity(0)))
    p.add_argument("--bin", default=os.path.join(ROOT, "build/Release/mtg"))
    p.add_argument("--max-waves", type=int, default=15)
    a = p.parse_args(argv)
    with open(a.cells) as f:
        cells = json.load(f)
    entries = cg.gauntlet()
    tables = cr.load_gauntlet_tables(a.baseline_dir, sorted({c["deck"] for c in cells}))
    cells = [c for c in cells if c["deck"] in tables and c["deck"] in entries]
    for i, c in enumerate(cells):
        c["id"] = "%s__g%d__c%d" % (c["deck"], c["gi"], i)
    # wave 0: the three fixed arms
    jobs = []
    for c in cells:
        t = tables[c["deck"]]
        for arm, block, attack in (("none", "none", "hold"), ("rule", "rule", "hold"), ("rule_all", "rule", "all")):
            jobs.append(base_job(c, t, entries, "%s__%s" % (c["id"], arm), block, attack, c["spec"]))
    res = run_batch(jobs, os.path.join(a.outdir, "w0"), a.bin, a.threads)
    state = {}
    for c in cells:
        r = res["%s__rule" % c["id"]]
        state[c["id"]] = {"pins": [], "k": r["k"], "blocks": r["blocks"], "swept": set(), "cands": {}}
        c["k"] = {arm: res["%s__%s" % (c["id"], arm)]["k"] for arm in ("none", "rule", "rule_all")}
        c["rule_blocks"] = [{"round": b["round"], "count": b["count"], "total": b["total"],
                             "capped": b.get("capped", 0), "plan": b["plan"]} for b in r["blocks"]]
    # clairvoyant waves
    for wave in range(1, a.max_waves + 1):
        jobs, todo = [], {}
        for c in cells:
            st = state[c["id"]]
            per = first_block_per_round(st["blocks"])
            nxt = [rd for rd in sorted(per) if rd not in st["swept"] and per[rd]["count"] >= 2 and rd <= st["k"]]
            if not nxt:
                continue
            rd = nxt[0]
            b = per[rd]
            todo[c["id"]] = (rd, b)
            st["cands"][rd] = {"count": b["count"], "total": b["total"], "capped": b.get("capped", 0)}
            if b.get("capped"):
                print("  [cap] %s round %d: the enumeration limit bound (%d+ declarations; the %d with the fewest "
                      "blockers are swept)" % (c["id"], rd, b["total"], b["count"]))
            t = tables[c["deck"]]
            pins = "".join(";block:%d:%d" % (pr, pi) for pr, pi in st["pins"])
            for i in range(b["count"]):
                if i == b["chosen"]:
                    continue
                jobs.append(base_job(c, t, entries, "%s__w%d__i%d" % (c["id"], wave, i), "rule", "hold",
                                     c["spec"] + pins + ";block:%d:%d" % (rd, i)))
        if not jobs:
            break
        res = run_batch(jobs, os.path.join(a.outdir, "w%d" % wave), a.bin, a.threads)
        for c in cells:
            if c["id"] not in todo:
                continue
            st = state[c["id"]]
            rd, b = todo[c["id"]]
            st["swept"].add(rd)
            best_i, best_k, best_blocks = None, st["k"], None
            for i in range(b["count"]):
                r = res.get("%s__w%d__i%d" % (c["id"], wave, i))
                if r is not None and r["k"] > best_k:
                    best_i, best_k, best_blocks = i, r["k"], r["blocks"]
            if best_i is not None:
                st["pins"].append((rd, best_i))
                st["k"] = best_k
                st["blocks"] = best_blocks
                st["swept"] = {x for x in st["swept"] if x <= rd}
        print("wave %d: %d jobs, %d cells swept" % (wave, len(jobs), len(todo)))
    for c in cells:
        st = state[c["id"]]
        c["k"]["clair"] = st["k"]
        c["clair_pins"] = st["pins"]
        c["cands"] = st["cands"]
    with open(os.path.join(a.outdir, "sweep.json"), "w") as f:
        json.dump(cells, f, indent=1)
    summarize(cells)


def summarize(cells):
    n = len(cells)
    if not n:
        print("no cells")
        return
    arms = ("rule", "rule_all", "clair")
    print("%d cells; kill round (16 = no kill by 15); shift vs `none` (bodies never block):" % n)
    for arm in arms:
        d = [c["k"][arm] - c["k"]["none"] for c in cells]
        print("  %-8s mean shift %+.3f  delayed %d  hastened %d  same %d" % (
            arm, sum(d) / n, sum(1 for x in d if x > 0), sum(1 for x in d if x < 0), sum(1 for x in d if x == 0)))
    by = defaultdict(list)
    for c in cells:
        by[c["deck"]].append(c)
    print("per gauntlet deck (cells; mean none -> rule / rule_all / clair):")
    for dk, lst in sorted(by.items()):
        m = lambda arm: sum(c["k"][arm] for c in lst) / len(lst)  # noqa: E731
        print("  %-14s %2d  %.2f -> %.2f / %.2f / %.2f" % (dk, len(lst), m("none"), m("rule"), m("rule_all"),
                                                          m("clair")))


if __name__ == "__main__":
    main()
