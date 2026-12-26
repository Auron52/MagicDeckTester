#!/usr/bin/env python3
"""OWNER VALUE, goldfish route (G1): how much a deck loses when one of its own permanents is exiled at the start of
its turn of round t. docs/design/duel-permanent-valuation.md section 4.2 is the design; the injection harness is
docs/design/control-inject-harness.md (ctrl_inject `exile:<t>:<class>:<i>`, the census of no-op index-999 effects).

MEASUREMENT ONLY. Nothing in the engine reads what this writes; the artifact is consumed only by a later, separately
A/B-ed and default-OFF lever (design section 7). The run is always ONE pooled `mtg --batch` per stage; the two stages
(census baseline, then the per-game arms) have a genuine data dependency: the arms need the baseline's candidate lists.

  make   <dir> --decks k,.. [--games N] [--rounds 2-5] [--classes nonland,land] [--identity k,..]
         stage 1 manifest: per deck one `<key>__base` job (ctrl_record + the census) on held-out seeds
         SEED_BASE + gi at the deck's shipped play setting, max_turns 15.
  arms   <dir> [--rounds 2-5]
         stage 2 manifest (<dir>/arms/manifest.json) from the stage-1 run: per (deck, class, round t, index i) one
         job over exactly the games whose census at round t lists a NEW name at index i (name-deduped: removing the
         second of two identical Llanowar Elves is the same experiment as removing the first), and that the base
         game had not already won before round t.
  plan   <dir> [--decks ..] [--games N] [--assume-names 4]
         core-hours before anything is launched (suite_cost.json; refined by the stage-1 census when it exists).
  report <dir> [--min-n 8]
         <dir>/ownvalue/<key>.ownvalue.json (format ownvalue-goldfish-v1) + <dir>/ownvalue/summary.txt: per (name,
         round) mean delay in rounds (unwon = 16), se, n; per name pooled; copies-present and partner splits; the
         split-half rank stability (Spearman, even vs odd gi) that is the table's first validity check.

Run each stage as ONE batch (small runs through the small-job lane):
  scripts/box_lane.sh --slots 2 -- build/Release/mtg --batch <dir>/manifest.json --threads 2 \\
      --game-log-dir <dir> > <dir>/batch.out 2> <dir>/batch.err
  (stage 2: the same with <dir>/arms/ in place of <dir>/)
"""
import argparse
import json
import math
import os
import sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import control_gauntlet as cg  # noqa: E402

FORMAT = "ownvalue-goldfish-v1"
SEED_BASE = 8900001                 # held out: the tiers (777,000..2,000,000; 1001..30521), the gauntlet 8100001,
#                                     the control games 8200001, the probes 7900001 / 8300001 / 8600001 / 8700001
HORIZON = cg.HORIZON                # 15: unwon = 16 (control_score.delay, censored "bound")
NOOP = 999
CLASSES = ("nonland", "land")


def census_spec(classes):
    return ";".join("exile:1-%d:%s:%d" % (HORIZON, c, NOOP) for c in classes)


def _rounds(s):
    a, _, b = s.partition("-")
    return list(range(int(a), int(b or a) + 1))


def _csv(s):
    return [x for x in (s or "").split(",") if x]


# ----------------------------------------------------------------------------------------------------------------
# stage 1
# ----------------------------------------------------------------------------------------------------------------

def cmd_make(a):
    import deck_registry
    suite = cg.load_suite()
    decks = _csv(a.decks)
    if not decks:
        raise SystemExit("--decks is required (suite keys, e.g. merfolk,stompy,cyclone,midrangeburn)")
    classes = _csv(a.classes)
    for c in classes:
        if c not in CLASSES:
            raise SystemExit("unknown class %s (one of %s)" % (c, ",".join(CLASSES)))
    for k in decks:
        if k not in suite:
            raise SystemExit("not a suite deck with a play-setting row: %s" % k)
        if not deck_registry.goldfish_enabled(os.path.join(ROOT, os.path.dirname(suite[k]["deck"]))):
            raise SystemExit("%s is goldfish-disabled (a control deck): its owner value needs the DUEL route (G2, "
                             "design section 4.3), not this one" % k)
    tree, dirty = cg.src_tree()
    os.makedirs(a.dir, exist_ok=True)
    sc, units = cg.load_cost()
    seeds = cg.regression_seeds()
    spec = census_spec(classes)
    jobs = []
    for k in decks:
        e = suite[k]
        ms = cg.play_cost_ms(k, e["budget"], sc, units, seeds)[0] or 0
        base = {"deck": e["deck"], "profile": e["profile"], "games": a.games, "seed": SEED_BASE, "game_index": 0,
                "budget_ms": e["budget"], "max_turns": HORIZON, "ctrl_record": True, "weight": int(ms * a.games)}
        jobs.append(dict(base, name="%s__base" % k, ctrl_inject=spec))
        if k in _csv(a.identity):
            jobs.append(dict(base, name="%s__plain" % k))   # no census: must be byte-identical (digest per game)
    meta = {"format": "ownvalue-run-v1", "seed_base": SEED_BASE, "src_tree": tree, "src_dirty": dirty,
            "classes": classes, "rounds": _rounds(a.rounds), "census": spec,
            "decks": {k: dict(suite[k], games=a.games) for k in decks},
            "stamps": {k: cg.deck_stamp(suite[k]) for k in decks}}
    with open(os.path.join(a.dir, "manifest.json"), "w") as f:
        json.dump({"jobs": jobs}, f, indent=1)
    with open(os.path.join(a.dir, "meta.json"), "w") as f:
        json.dump(meta, f, indent=1)
    print("stage 1: %d jobs, %d decks, %d games -> %s/manifest.json" % (len(jobs), len(decks),
                                                                      sum(j["games"] for j in jobs), a.dir))
    if dirty:
        print("WARNING: src/ is dirty; the stamp's src_tree does not describe the binary")


# ----------------------------------------------------------------------------------------------------------------
# reading a run
# ----------------------------------------------------------------------------------------------------------------

def read_run(d):
    """-> (stderr lines, {job: {gi: (wt, digest)}}). Missing files read as empty (an unfinished run)."""
    err = []
    p = os.path.join(d, "batch.err")
    if os.path.exists(p):
        with open(p, errors="replace") as f:
            err = f.read().splitlines()
    wins = {}
    if os.path.isdir(d):
        for fn in os.listdir(d):
            if fn.endswith(".wins"):
                wins[fn[:-5]] = cg.read_wins(os.path.join(d, fn))
    return err, wins


def census_by_game(inject_recs, classes):
    """[ctrl-inject] records of one base job -> {gi: {class: {round: [names]}, "features": {round: {...}}}}."""
    spec_class = {"exile:1-%d:%s:%d" % (HORIZON, c, NOOP): c for c in classes}
    out = defaultdict(lambda: defaultdict(dict))
    for r in inject_recs:
        c = spec_class.get(r.get("effect"))
        if c is None:
            continue
        out[r["gi"]][c][r["round"]] = list(r.get("candidates") or [])
        if c == classes[0]:
            out[r["gi"]]["features"][r["round"]] = r.get("features") or {}
    return out


def base_games(meta, err, wins):
    """-> {key: {gi: {"k": kill round or None, "census": {...}}}} and the identity check {key: (same, n)}."""
    _, injects, _ = cg.parse_stderr(err)
    out, ident = {}, {}
    for key in meta["decks"]:
        job = "%s__base" % key
        w = wins.get(job)
        if w is None:
            continue
        cen = census_by_game(injects.get(job, []), meta["classes"])
        out[key] = {gi: {"k": cg.kill_round(w[gi][0]), "census": cen.get(gi, {})} for gi in w}
        twin = wins.get("%s__plain" % key)
        if twin is not None:
            ident[key] = (sum(1 for gi in w if gi in twin and twin[gi] == w[gi]), sum(1 for gi in w if gi in twin))
    return out, ident


def reached(g, t):
    return g["k"] is None or g["k"] >= t


def new_name_indices(names):
    """Indices of the first occurrence of each name (the name-dedupe of the sweep)."""
    seen, out = set(), []
    for i, n in enumerate(names or []):
        if n not in seen:
            seen.add(n)
            out.append(i)
    return out


def plan_arms(games, classes, rounds):
    """games {gi: {"k", "census"}} of ONE deck -> [{"arm", "class", "t", "index", "spec", "run": [gi],
    "names": {gi: name}}]."""
    arms = []
    for c in classes:
        for t in rounds:
            per = {}
            for gi, g in games.items():
                if not reached(g, t):
                    continue
                names = g["census"].get(c, {}).get(t)
                for i in new_name_indices(names):
                    per.setdefault(i, {})[gi] = names[i]
            for i in sorted(per):
                run = sorted(per[i])
                arms.append({"arm": "%s_r%d_i%d" % (c, t, i), "class": c, "t": t, "index": i,
                             "spec": "exile:%d:%s:%d" % (t, c, i), "run": run, "names": per[i]})
    return arms


def arm_job(key, entry, seed_base, arm):
    gis = arm["run"]
    lo, hi = gis[0], gis[-1]
    skip = sorted(set(range(lo, hi + 1)) - set(gis))
    j = {"name": "%s__%s" % (key, arm["arm"]), "deck": entry["deck"], "profile": entry["profile"],
         "games": hi - lo + 1, "seed": seed_base + lo, "game_index": lo, "budget_ms": entry["budget"],
         "max_turns": HORIZON, "ctrl_inject": arm["spec"]}
    if skip:
        j["skip_games"] = skip
    return j


def _meta(d):
    with open(os.path.join(d, "meta.json")) as f:
        return json.load(f)


# ----------------------------------------------------------------------------------------------------------------
# stage 2
# ----------------------------------------------------------------------------------------------------------------

def cmd_arms(a):
    meta = _meta(a.dir)
    rounds = _rounds(a.rounds) if a.rounds else meta["rounds"]
    err, wins = read_run(a.dir)
    games, ident = base_games(meta, err, wins)
    for key, (same, n) in sorted(ident.items()):
        flag = "OK" if same == n else "FAIL: the census changed play; do NOT build arms on it"
        print("identity %s: %d/%d games byte-identical  %s" % (key, same, n, flag))
        if same != n:
            raise SystemExit(2)
    jobs, plan = [], {}
    for key, gs in sorted(games.items()):
        arms = plan_arms(gs, meta["classes"], rounds)
        plan[key] = arms
        for arm in arms:
            jobs.append(arm_job(key, meta["decks"][key], meta["seed_base"], arm))
        print("%-14s %4d base games, %4d arms, %6d arm games" % (key, len(gs), len(arms),
                                                                 sum(len(x["run"]) for x in arms)))
    missing = sorted(set(meta["decks"]) - set(games))
    if missing:
        print("NO stage-1 result for: %s (run stage 1 to completion first)" % ", ".join(missing))
    out = os.path.join(a.dir, "arms")
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "manifest.json"), "w") as f:
        json.dump({"jobs": jobs}, f, indent=1)
    with open(os.path.join(out, "plan.json"), "w") as f:
        json.dump({"rounds": rounds, "arms": plan}, f, indent=1)
    n_games = sum(j["games"] - len(j.get("skip_games", [])) for j in jobs)
    print("stage 2: %d jobs, %d games -> %s/manifest.json" % (len(jobs), n_games, out))


# ----------------------------------------------------------------------------------------------------------------
# report
# ----------------------------------------------------------------------------------------------------------------

def ranks(xs):
    order = sorted(range(len(xs)), key=lambda i: xs[i])
    r = [0.0] * len(xs)
    i = 0
    while i < len(order):
        j = i
        while j + 1 < len(order) and xs[order[j + 1]] == xs[order[i]]:
            j += 1
        for k in range(i, j + 1):
            r[order[k]] = (i + j) / 2.0
        i = j + 1
    return r


def spearman(a, b):
    if len(a) < 3:
        return None
    ra, rb = ranks(a), ranks(b)
    ma, mb = sum(ra) / len(ra), sum(rb) / len(rb)
    num = sum((x - ma) * (y - mb) for x, y in zip(ra, rb))
    den = math.sqrt(sum((x - ma) ** 2 for x in ra) * sum((y - mb) ** 2 for y in rb))
    return num / den if den > 0 else None


def collect_samples(meta, base, plan, arm_err, arm_wins):
    """-> ({key: [sample]}, {key: {"mismatch": n, "noop": n, "missing": n}}). A sample is one (game, round, name)
    removal: {"gi", "t", "class", "name", "delay", "copies", "with": [other names of the class present]}."""
    _, injects, _ = cg.parse_stderr(arm_err)
    samples, bad = defaultdict(list), defaultdict(lambda: {"mismatch": 0, "noop": 0, "missing": 0})
    for key, arms in plan.items():
        for arm in arms:
            job = "%s__%s" % (key, arm["arm"])
            w = arm_wins.get(job, {})
            hit = {}
            for r in injects.get(job, []):
                hit[r["gi"]] = r
            for gi_s, name in arm["names"].items():
                gi = int(gi_s)
                if gi not in w:
                    bad[key]["missing"] += 1
                    continue
                r = hit.get(gi)
                if r is None or not r.get("applied"):
                    bad[key]["noop"] += 1        # the base game said a candidate was there; the arm found none
                    continue
                if (r.get("what") or [None])[0] != name:
                    bad[key]["mismatch"] += 1    # the arm's game had diverged before round t: not the base board
                    continue
                cands = base[key][gi]["census"].get(arm["class"], {}).get(arm["t"]) or []
                samples[key].append({"gi": gi, "t": arm["t"], "class": arm["class"], "name": name,
                                     "delay": cg.game_delay(base[key][gi]["k"], cg.kill_round(w[gi][0])),
                                     "copies": cands.count(name),
                                     "with": sorted(set(n for n in cands if n != name))})
    return samples, bad


def summarize(samples, min_n):
    """One deck's samples -> the artifact's rows."""
    by_nt, by_n = defaultdict(list), defaultdict(list)
    for s in samples:
        by_nt[(s["class"], s["name"], s["t"])].append(s)
        by_n[(s["class"], s["name"])].append(s)
    rows = []
    for (c, name), ss in sorted(by_n.items()):
        m, se, n = cg.mean_se([s["delay"] for s in ss])
        row = {"name": name, "class": c, "mean": m, "se": se, "n": n, "by_round": {}, "copies": {}, "splits": []}
        for (c2, n2, t), st in sorted(by_nt.items()):
            if (c2, n2) == (c, name):
                mt, set_, nt = cg.mean_se([s["delay"] for s in st])
                row["by_round"][str(t)] = {"mean": mt, "se": set_, "n": nt}
        for key, pred in (("1", lambda s: s["copies"] == 1), ("2+", lambda s: s["copies"] >= 2)):
            mc, sc_, nc = cg.mean_se([s["delay"] for s in ss if pred(s)])
            if nc:
                row["copies"][key] = {"mean": mc, "se": sc_, "n": nc}
        partners = defaultdict(int)
        for s in ss:
            for o in s["with"]:
                partners[o] += 1
        for o, cnt in sorted(partners.items(), key=lambda kv: -kv[1]):
            yes = [s["delay"] for s in ss if o in s["with"]]
            no = [s["delay"] for s in ss if o not in s["with"]]
            my, sy, ny = cg.mean_se(yes)
            mn, sn, nn = cg.mean_se(no)
            if ny < min_n or nn < min_n or sy is None or sn is None:
                continue
            diff = my - mn
            se_d = math.sqrt(sy * sy + sn * sn)
            if abs(diff) > 0 and abs(diff) >= 2 * se_d:
                row["splits"].append({"with": o, "mean_with": my, "n_with": ny, "mean_without": mn,
                                      "n_without": nn, "diff": diff, "se": se_d})
        row["splits"] = sorted(row["splits"], key=lambda x: -abs(x["diff"]))[:3]
        rows.append(row)
    rows.sort(key=lambda r: -(r["mean"] or 0))
    return rows


def split_half(samples, min_n):
    """Per-name mean on even vs odd gi; Spearman over names with >= min_n samples in both halves."""
    h = [defaultdict(list), defaultdict(list)]
    for s in samples:
        h[s["gi"] % 2][(s["class"], s["name"])].append(s["delay"])
    names = [k for k in h[0] if len(h[0][k]) >= min_n and len(h[1].get(k, [])) >= min_n]
    a = [sum(h[0][k]) / len(h[0][k]) for k in names]
    b = [sum(h[1][k]) / len(h[1][k]) for k in names]
    return spearman(a, b), len(names)


def cmd_report(a):
    meta = _meta(a.dir)
    err, wins = read_run(a.dir)
    base, ident = base_games(meta, err, wins)
    adir = os.path.join(a.dir, "arms")
    with open(os.path.join(adir, "plan.json")) as f:
        pj = json.load(f)
    plan, plan_rounds = pj["arms"], pj["rounds"]
    aerr, awins = read_run(adir)
    samples, bad = collect_samples(meta, base, plan, aerr, awins)
    out = os.path.join(a.dir, "ownvalue")
    os.makedirs(out, exist_ok=True)
    lines = ["owner value (goldfish G1): exile at the START of the owner's turn of round t; delay in rounds of the "
             "owner's kill (unwon = %d); seeds %d + gi; src %s%s" % (HORIZON + 1, meta["seed_base"],
                                                                     meta["src_tree"][:12],
                                                                     " (DIRTY)" if meta.get("src_dirty") else "")]
    for key in sorted(samples):
        rows = summarize(samples[key], a.min_n)
        rho, nn = split_half(samples[key], a.min_n)
        art = {"format": FORMAT, "deck": key, "deck_file": meta["decks"][key]["deck"],
               "profile": meta["decks"][key]["profile"],
               "stamp": dict(meta["stamps"][key], src_tree=meta["src_tree"], src_dirty=meta.get("src_dirty"),
                             seed_base=meta["seed_base"], games=meta["decks"][key]["games"],
                             budget_ms=meta["decks"][key]["budget"], max_turns=HORIZON, rounds=plan_rounds,
                             census=meta["census"]),
               "units": "rounds of the owner's goldfish kill delayed by exiling one copy (unwon = %d)" % (HORIZON + 1),
               "validation": {"split_half_spearman": rho, "split_half_names": nn, "dropped": bad[key],
                              "identity": ident.get(key)},
               "rows": rows}
        with open(os.path.join(out, "%s.ownvalue.json" % key), "w") as f:
            json.dump(art, f, indent=1)
        lines.append("")
        lines.append("== %s: %d removals, split-half Spearman %s over %d names; dropped %s" % (
            key, len(samples[key]), "n/a" if rho is None else "%.2f" % rho, nn, dict(bad[key])))
        lines.append("  %-28s %-7s %6s %6s %5s  %s" % ("name", "class", "mean", "se", "n", "by round t: mean (n)"))
        for r in rows:
            br = "  ".join("t%s %.2f (%d)" % (t, v["mean"], v["n"]) for t, v in sorted(r["by_round"].items()))
            lines.append("  %-28s %-7s %6.2f %6s %5d  %s" % (r["name"][:28], r["class"], r["mean"] or 0,
                                                             "-" if r["se"] is None else "%.2f" % r["se"], r["n"], br))
            for sp in r["splits"]:
                lines.append("      with %-22s %.2f (n %d) vs without %.2f (n %d): %+.2f +- %.2f" % (
                    sp["with"][:22], sp["mean_with"], sp["n_with"], sp["mean_without"], sp["n_without"], sp["diff"],
                    sp["se"]))
    with open(os.path.join(out, "summary.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


# ----------------------------------------------------------------------------------------------------------------
# plan
# ----------------------------------------------------------------------------------------------------------------

def cmd_plan(a):
    suite = cg.load_suite()
    sc, units = cg.load_cost()
    seeds = cg.regression_seeds()
    meta = None
    if a.dir and os.path.exists(os.path.join(a.dir, "meta.json")):
        meta = _meta(a.dir)
    decks = _csv(a.decks) or (list(meta["decks"]) if meta else [])
    rounds = _rounds(a.rounds)
    classes = _csv(a.classes)
    measured = {}
    if meta:
        err, wins = read_run(a.dir)
        base, _ = base_games(meta, err, wins)
        for key, gs in base.items():
            measured[key] = sum(len(x["run"]) for x in plan_arms(gs, meta["classes"], rounds)) / max(1, len(gs))
    tot = 0.0
    print("%-14s %8s %7s %10s %10s" % ("deck", "ms/game", "arms/g", "base c-h", "arms c-h"))
    for k in decks:
        ms = cg.play_cost_ms(k, suite[k]["budget"], sc, units, seeds)[1] or 0
        per = measured.get(k, a.assume_names * len(rounds) * len(classes))
        b = ms * a.games / 3.6e6
        r = ms * a.games * per / 3.6e6
        tot += b + r
        print("%-14s %8.0f %7.1f %10.2f %10.2f%s" % (k, ms, per, b, r, "" if k in measured else "  (assumed)"))
    print("total %.1f core-hours" % tot)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("make")
    m.add_argument("dir")
    m.add_argument("--decks", required=True)
    m.add_argument("--games", type=int, default=200)
    m.add_argument("--rounds", default="2-5")
    m.add_argument("--classes", default="nonland,land")
    m.add_argument("--identity", default="")
    m.set_defaults(fn=cmd_make)
    r = sub.add_parser("arms")
    r.add_argument("dir")
    r.add_argument("--rounds", default="")
    r.set_defaults(fn=cmd_arms)
    q = sub.add_parser("report")
    q.add_argument("dir")
    q.add_argument("--min-n", type=int, default=8)
    q.set_defaults(fn=cmd_report)
    c = sub.add_parser("plan")
    c.add_argument("dir", nargs="?", default="")
    c.add_argument("--decks", default="")
    c.add_argument("--games", type=int, default=200)
    c.add_argument("--rounds", default="2-5")
    c.add_argument("--classes", default="nonland,land")
    c.add_argument("--assume-names", type=float, default=4.0)
    c.set_defaults(fn=cmd_plan)
    a = p.parse_args(argv)
    a.fn(a)


if __name__ == "__main__":
    main()
