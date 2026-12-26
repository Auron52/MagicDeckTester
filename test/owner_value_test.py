#!/usr/bin/env python3
"""Test of scripts/owner_value.py, the goldfish owner-value generator (docs/design/duel-permanent-valuation.md
section 4.2). Synthetic data only: no engine, no build.

Covers: the census reader (the no-op index-999 exile lines, per class and round), the arm planner (round
screening against the base kill, the name dedupe, the per-index run sets and the job's seed / game_index /
skip_games pairing), the sample collector's three drop reasons (missing game, no-op arm, diverged arm whose target
name differs), the delay convention (unwon = 16, an unwon base gives 0), the per-name / per-round / copies rows,
the partner split, and the split-half Spearman.

    python3 test/owner_value_test.py
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import owner_value as ov  # noqa: E402

FAILS = []


def check(cond, what, detail=None):
    print(("ok    " if cond else "FAIL  ") + what)
    if not cond:
        FAILS.append(what)
        if detail is not None:
            print("      ", detail)


def cen(gi, cls, rnd, names):
    return {"job": "d__base", "gi": gi, "round": rnd, "effect": "exile:1-15:%s:999" % cls, "count": len(names),
            "candidates": names, "applied": 0, "features": {"lands_bf": rnd}}


def main():
    classes = ["nonland", "land"]
    recs = [cen(0, "nonland", 2, ["Elf", "Elf", "Lord"]), cen(0, "land", 2, ["Forest"]),
            cen(0, "nonland", 3, ["Elf", "Lord"]), cen(1, "nonland", 2, ["Lord"]),
            {"job": "d__base", "gi": 1, "round": 2, "effect": "exile:3:nonland:0", "candidates": ["X"]}]
    c = ov.census_by_game(recs, classes)
    check(c[0]["nonland"][2] == ["Elf", "Elf", "Lord"] and c[0]["land"][2] == ["Forest"], "census: per class/round")
    check(c[0]["features"][2] == {"lands_bf": 2}, "census: features from the first class")
    check("X" not in sum((v for v in c[1]["nonland"].values()), []), "census: a real effect line is not census")
    check(ov.new_name_indices(["Elf", "Elf", "Lord", "Elf"]) == [0, 2], "dedupe: first index of each name")

    games = {0: {"k": 3, "census": c[0]}, 1: {"k": 1, "census": c[1]}, 2: {"k": None, "census": c[1]}}
    arms = ov.plan_arms(games, classes, [2, 3])
    by = {a["arm"]: a for a in arms}
    check(set(by) == {"nonland_r2_i0", "nonland_r2_i2", "land_r2_i0", "nonland_r3_i0", "nonland_r3_i1"},
          "plan: arm set", sorted(by))
    check(by["nonland_r2_i0"]["run"] == [0, 2] and by["nonland_r2_i0"]["names"] == {0: "Elf", 2: "Lord"},
          "plan: game 1 (won round 1) screened out; game 2 (unwon) kept", by["nonland_r2_i0"])
    check(by["nonland_r2_i2"]["names"] == {0: "Lord"}, "plan: index 2 = Lord (index 1 is the duplicate Elf)")
    check(by["nonland_r3_i1"]["run"] == [0], "plan: round 3 reached by game 0 (killed round 3)")
    entry = {"deck": "decks/D/D.cod", "profile": "decks/D/D.profile.json", "budget": 20}
    j = ov.arm_job("d", entry, 100, {"arm": "x", "spec": "exile:2:nonland:0", "run": [3, 5, 6]})
    check(j["seed"] == 103 and j["game_index"] == 3 and j["games"] == 4 and j["skip_games"] == [4],
          "arm job: seed / game_index / games / skip_games pairing", j)
    check(j["max_turns"] == 15 and j["ctrl_inject"] == "exile:2:nonland:0" and j["budget_ms"] == 20, "arm job: fields")

    base = {"d": {0: {"k": 3, "census": c[0]}, 2: {"k": None, "census": c[1]}, 4: {"k": 4, "census": c[0]}}}
    plan = {"d": [{"arm": "nonland_r2_i0", "class": "nonland", "t": 2, "index": 0,
                   "names": {"0": "Elf", "2": "Lord", "4": "Elf", "6": "Elf"}}]}

    def inj(gi, what, applied=1):
        return '[ctrl-inject] {"job":"d__nonland_r2_i0","gi":%d,"round":2,"effect":"exile:2:nonland:0",' \
               '"what":["%s"],"applied":%d}' % (gi, what, applied)
    err = [inj(0, "Elf"), inj(2, "Lord"), inj(4, "Lord")]   # gi 4: diverged (Lord where the base had Elf)
    wins = {"d__nonland_r2_i0": {0: (5, "a"), 2: (-1, "b"), 4: (6, "c")}}   # gi 6: missing
    s, bad = ov.collect_samples({}, base, plan, err, wins)
    check(bad["d"] == {"mismatch": 1, "noop": 0, "missing": 1}, "collect: drop reasons", dict(bad["d"]))
    got = sorted((x["gi"], x["delay"], x["copies"], tuple(x["with"])) for x in s["d"])
    check(got == [(0, 2.0, 2, ("Lord",)), (2, 0.0, 1, ())], "collect: delays (unwon base -> 0) and context", got)
    err2 = [inj(0, "Elf", applied=0)]
    s2, bad2 = ov.collect_samples({}, base, {"d": [dict(plan["d"][0], names={"0": "Elf"})]}, err2, wins)
    check(bad2["d"]["noop"] == 1 and not s2["d"], "collect: a no-op arm is dropped, never scored 0")
    base_u = {"d": {0: {"k": 3, "census": c[0]}}}
    s3, _ = ov.collect_samples({}, base_u, {"d": [dict(plan["d"][0], names={"0": "Elf"})]}, [inj(0, "Elf")],
                               {"d__nonland_r2_i0": {0: (-1, "z")}})
    check(s3["d"][0]["delay"] == 13.0, "collect: arm unwon -> 16 - base kill", s3["d"])

    # rows: Elf removed 10x at t2 (delay 1, with Lord present half the time: delay 2 with Lord, 0 without).
    samples = []
    for gi in range(20):
        lord = gi % 4 < 2
        samples.append({"gi": gi, "t": 2, "class": "nonland", "name": "Elf", "delay": 2.0 if lord else 0.0,
                        "copies": 1 + (gi % 3 == 0), "with": ["Lord"] if lord else []})
        samples.append({"gi": gi, "t": 3, "class": "nonland", "name": "Lord", "delay": 3.0 + (gi % 4) * 0.1,
                        "copies": 1, "with": []})
        samples.append({"gi": gi, "t": 3, "class": "land", "name": "Forest", "delay": 0.5, "copies": 1, "with": []})
    rows = ov.summarize(samples, 8)
    check([r["name"] for r in rows] == ["Lord", "Elf", "Forest"], "rows: sorted by mean, largest first")
    elf = rows[1]
    check(abs(elf["mean"] - 1.0) < 1e-9 and elf["n"] == 20 and elf["by_round"]["2"]["n"] == 20, "rows: Elf mean/n")
    check(set(elf["copies"]) == {"1", "2+"} and elf["copies"]["2+"]["n"] == 7, "rows: copies split", elf["copies"])
    check(len(elf["splits"]) == 1 and elf["splits"][0]["with"] == "Lord" and abs(elf["splits"][0]["diff"] - 2) < 1e-9,
          "rows: partner split found (Elf worth 2 with Lord, 0 without)", elf["splits"])
    rho, nn = ov.split_half(samples, 8)
    check(nn == 3 and rho is not None and rho > 0.9, "split half: three names, same order in both halves", (rho, nn))
    check(abs(ov.spearman([1, 2, 3, 4], [10, 20, 30, 40]) - 1.0) < 1e-9, "spearman: monotone = 1")
    check(abs(ov.spearman([1, 2, 3, 4], [4, 3, 2, 1]) + 1.0) < 1e-9, "spearman: reversed = -1")
    check(ov.ranks([5, 1, 5]) == [1.5, 0.0, 1.5], "ranks: ties averaged")
    check(ov.census_spec(["nonland"]) == "exile:1-15:nonland:999", "census spec")

    print("\n%d FAIL" % len(FAILS) if FAILS else "\nALL OK")
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
