#!/usr/bin/env python3
"""Control-mode BLOCKING: the clairvoyant ATTACK sweep (docs/design/control-scoring-mode.md 5.6.1, step 4 revised).

The attack counterpart of control_block_sweep.py. It validates the gauntlet deck's hold-back rule (which attackers stay
home when our blockers would kill them) against the attacker's clairvoyant best declaration. For each cell (a gauntlet
deck, a baseline game gi, an injected schedule that holds `body` effects) it plays, with the defender's block rule on:

  none      ctrl_block none: our bodies are on the battlefield but never block (the unblocked reference);
  oldbin    the PRE-AUDIT binary (--old-bin), ctrl_attack hold: the old 2:1 rule with the old trade value;
  old       ctrl_attack hold_old: the old 2:1 rule on this binary (keyword audit applied);
  new       ctrl_attack hold: the clock rule;
  all       ctrl_attack all: attack with everything;
  clair     the CLAIRVOYANT attack choice: starting from `new`, round by round, the alternatives of that round's first
            real-game attack declaration (an `attack:R:M` pin: M = the candidates held) are played and the one with
            the EARLIEST gauntlet kill is kept (a tie keeps the rule's). Alternatives: the rule's mask, attack-all,
            hold every threatened candidate, and per-attacker hold subsets of the threatened ones, up to --max-alts,
            plus "attack with everything from this round on" (pins mask 0 on every later round too: a one-round
            change that the rule undoes next round cannot show a gain that needs two attacking rounds).
            Waves are rounds (a genuine data dependency); each wave pools every cell into ONE batch.

    python3 scripts/control_attack_sweep.py cells.json OUTDIR [--bin build/Release/mtg] [--old-bin PATH]
                                            [--threads N] [--max-alts 12]

cells.json: [{"deck": "<gauntlet key>", "gi": <int>, "spec": "<ctrl_inject spec>", "tag": "<free text>"}, ...]
Writes OUTDIR/sweep.json and OUTDIR/summary.txt: per-deck kill rounds, shifts vs `none` and vs `clair`, the share of
the clairvoyant gain each rule recovers (relative to attack-all), the 3+-turn grind counts, and the pump census.
A kill round is the .wins turn (1..15); no kill by 15 counts as 16 (W_UNWON).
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
NEW_ARMS = (("none", "none", None), ("old", "rule", "hold_old"), ("new", "rule", "hold"), ("all", "rule", "all"))


def kval(wt):
    k = cg.kill_round(wt, cr.MAP_H)
    return UNWON if k is None else k


def job(cell, table, entries, name, block, attack, spec):
    gi = cell["gi"]
    j = {"name": name, "deck": entries[cell["deck"]]["deck"], "profile": entries[cell["deck"]]["profile"],
         "games": 1, "seed": table["stamp"]["seed_base"] + gi, "game_index": gi,
         "budget_ms": table["stamp"]["budget_ms"], "max_turns": cr.MAP_H, "ctrl_inject": spec, "ctrl_block": block}
    if attack is not None:
        j["ctrl_attack"] = attack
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
    lines = defaultdict(list)
    with open(os.path.join(d, "batch.err"), errors="replace") as f:
        for line in f:
            if line.startswith("[ctrl-inject] "):
                r = json.loads(line[14:])
                if r.get("phase") in ("block", "attack"):
                    lines[r["job"]].append(r)
    cpu = {}
    with open(os.path.join(d, "batch.out"), errors="replace") as f:
        for line in f:
            if ": played=" in line and " cpu=" in line:
                nm = line.split(":", 1)[0]
                try:
                    cpu[nm] = int(line.rsplit(" cpu=", 1)[1].split()[0])
                except ValueError:
                    pass
    res = {}
    for j in jobs:
        w = cg.read_wins(os.path.join(d, j["name"] + ".wins"))
        wt = w[j["game_index"]][0]
        ls = lines.get(j["name"], [])
        res[j["name"]] = {"k": kval(wt), "wt": wt, "cpu": cpu.get(j["name"]),
                          "attacks": [r for r in ls if r["phase"] == "attack"],
                          "blocks": [r for r in ls if r["phase"] == "block"]}
    return res


def first_attack_per_round(attacks):
    out = {}
    for r in attacks:
        out.setdefault(r["round"], r)
    return out


def bits(m):
    return [i for i in range(62) if (m >> i) & 1]


def alternatives(a, cap):
    """Hold masks for one declaration: the rule's first (index 0), then attack-all, hold-all-threatened, holding
    each threatened candidate alone, holding all but one, then the remaining subsets by size, up to `cap`."""
    rule = a["rule_mask"]
    t = a["threat_mask"] | rule
    tb = bits(t)
    order = [rule, 0, t]
    order += [1 << i for i in tb]
    order += [t & ~(1 << i) for i in tb]
    if len(tb) <= 4:
        subs = []
        for m in range(1 << len(tb)):
            mm = 0
            for j, i in enumerate(tb):
                if (m >> j) & 1:
                    mm |= 1 << i
            subs.append(mm)
        subs.sort(key=lambda x: (bin(x).count("1"), x))
        order += subs
    out = []
    for m in order:
        if m not in out:
            out.append(m)
        if len(out) >= cap:
            break
    return out


def attacked_threatened(a):
    """How many threatened candidates attacked in this declaration."""
    held = a["pin"] if a.get("pin", -1) >= 0 else a["rule_mask"]
    n = 0
    for i, c in enumerate(a["cands"]):
        thr = c.rsplit("|", 1)[-1] == "1"
        if thr and i < 62 and not ((held >> i) & 1):
            n += 1
    return n


def grind_run(attacks, k):
    """The longest run of consecutive rounds (up to the kill) in which the attacker sent a threatened creature."""
    per = first_attack_per_round(attacks)
    best = run = 0
    prev = None
    for rd in sorted(per):
        if rd > k:
            break
        if attacked_threatened(per[rd]) > 0:
            run = run + 1 if prev is not None and rd == prev + 1 else 1
        else:
            run = 0
        prev = rd
        best = max(best, run)
    return best


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("cells")
    p.add_argument("outdir")
    p.add_argument("--baseline-dir", default=cr.BASELINE40)
    p.add_argument("--threads", type=int, default=len(os.sched_getaffinity(0)))
    p.add_argument("--bin", default=os.path.join(ROOT, "build/Release/mtg"))
    p.add_argument("--old-bin", default=None, help="the pre-audit binary for the `oldbin` arm (omit to skip it)")
    p.add_argument("--max-alts", type=int, default=12)
    p.add_argument("--max-waves", type=int, default=40)
    p.add_argument("--wave0-only-new", action="store_true",
                   help="play only the `new` arm, no clairvoyant waves (a variant run of the hold-back rule)")
    a = p.parse_args(argv)
    with open(a.cells) as f:
        cells = json.load(f)
    entries = cg.gauntlet()
    tables = cr.load_gauntlet_tables(a.baseline_dir, sorted({c["deck"] for c in cells}))
    cells = [c for c in cells if c["deck"] in tables and c["deck"] in entries]
    for i, c in enumerate(cells):
        c["id"] = "%s__g%d__c%d" % (c["deck"], c["gi"], i)
    # wave 0: the fixed arms (one pooled batch per binary)
    if a.wave0_only_new:
        jobs = [job(c, tables[c["deck"]], entries, "%s__new" % c["id"], "rule", "hold", c["spec"]) for c in cells]
        res = run_batch(jobs, os.path.join(a.outdir, "w0"), a.bin, a.threads)
        with open(os.path.join(a.outdir, "new_only.json"), "w") as f:
            json.dump({c["id"]: {"k": res["%s__new" % c["id"]]["k"], "cpu": res["%s__new" % c["id"]]["cpu"],
                                 "grind": grind_run(res["%s__new" % c["id"]]["attacks"],
                                                    res["%s__new" % c["id"]]["k"])} for c in cells}, f, indent=1)
        return
    jobs = []
    for c in cells:
        t = tables[c["deck"]]
        for arm, block, attack in NEW_ARMS:
            jobs.append(job(c, t, entries, "%s__%s" % (c["id"], arm), block, attack, c["spec"]))
    res = run_batch(jobs, os.path.join(a.outdir, "w0"), a.bin, a.threads)
    if a.old_bin:
        ojobs = [job(c, tables[c["deck"]], entries, "%s__oldbin" % c["id"], "rule", "hold", c["spec"]) for c in cells]
        res.update(run_batch(ojobs, os.path.join(a.outdir, "w0old"), a.old_bin, a.threads))
    arms = [x[0] for x in NEW_ARMS] + (["oldbin"] if a.old_bin else [])
    state = {}
    for c in cells:
        r = res["%s__new" % c["id"]]
        state[c["id"]] = {"pins": [], "k": r["k"], "attacks": r["attacks"], "swept": set(), "alts": {}}
        c["k"] = {arm: res["%s__%s" % (c["id"], arm)]["k"] for arm in arms}
        c["cpu"] = {arm: res["%s__%s" % (c["id"], arm)]["cpu"] for arm in arms}
        c["grind"] = {arm: grind_run(res["%s__%s" % (c["id"], arm)]["attacks"], c["k"][arm])
                      for arm in arms if arm not in ("none", "oldbin")}
        pumped = differs = combats = 0
        for arm in ("old", "new", "all"):
            for b in res["%s__%s" % (c["id"], arm)]["blocks"]:
                if b.get("pumped", -1) >= 0:
                    combats += 1
                    pumped += b["pumped"]
                    differs += 1 if b.get("pump_differs", 0) == 1 else 0
        c["pump"] = {"combats": combats, "pumped": pumped, "differs": differs}
        c["attack_lines"] = {arm: res["%s__%s" % (c["id"], arm)]["attacks"] for arm in ("old", "new", "all")}
    # clairvoyant waves, from the new rule's line
    for wave in range(1, a.max_waves + 1):
        jobs, todo = [], {}
        for c in cells:
            st = state[c["id"]]
            if st.get("frozen"):
                continue
            per = first_attack_per_round(st["attacks"])
            nxt = []
            for rd in sorted(per):
                if rd in st["swept"] or rd > st["k"]:
                    continue
                if len(alternatives(per[rd], a.max_alts)) >= 2 or (per[rd]["cands"] and per[rd]["rule_mask"]):
                    nxt.append(rd)
            if not nxt:
                continue
            rd = nxt[0]
            alts = [";attack:%d:%d" % (rd, m) for m in alternatives(per[rd], a.max_alts)]
            alts.append("".join(";attack:%d:0" % r for r in range(rd, cr.MAP_H + 1)))   # attack-all from here on
            todo[c["id"]] = (rd, alts)
            st["alts"][rd] = alts
            t = tables[c["deck"]]
            pins = "".join(st["pins"])
            for i, m in enumerate(alts):
                if i == 0:
                    continue   # the rule's own mask: the current line
                jobs.append(job(c, t, entries, "%s__w%d__i%d" % (c["id"], wave, i), "rule", "hold",
                                c["spec"] + pins + m))
        if not jobs:
            break
        res = run_batch(jobs, os.path.join(a.outdir, "w%d" % wave), a.bin, a.threads)
        for c in cells:
            if c["id"] not in todo:
                continue
            st = state[c["id"]]
            rd, alts = todo[c["id"]]
            st["swept"].add(rd)
            best_i, best_k, best_att = None, st["k"], None
            for i in range(1, len(alts)):
                r = res.get("%s__w%d__i%d" % (c["id"], wave, i))
                if r is not None and r["k"] < best_k:
                    best_i, best_k, best_att = i, r["k"], r["attacks"]
            if best_i is not None:
                st["pins"].append(alts[best_i])
                st["k"] = best_k
                st["attacks"] = best_att
                if best_i == len(alts) - 1:
                    st["frozen"] = True   # every later round is pinned to attack-all: nothing left to sweep
                st["swept"] = {x for x in st["swept"] if x <= rd}
        print("wave %d: %d jobs, %d cells swept" % (wave, len(jobs), len(todo)), flush=True)
    for c in cells:
        st = state[c["id"]]
        c["k"]["clair"] = st["k"]
        c["clair_pins"] = st["pins"]
        c["grind"]["clair"] = grind_run(st["attacks"], st["k"])
        c["alts"] = {str(k): v for k, v in st["alts"].items()}
    with open(os.path.join(a.outdir, "sweep.json"), "w") as f:
        json.dump(cells, f, indent=1)
    text = summarize(cells, arms + ["clair"])
    with open(os.path.join(a.outdir, "summary.txt"), "w") as f:
        f.write(text)
    print(text)


def summarize(cells, arms):
    # `best`: the earliest kill any arm found -- the round-by-round clairvoyant sweep is greedy, so an arm can beat it.
    for c in cells:
        c["k"]["best"] = min(c["k"][a] for a in arms if a != "none")
    arms = list(arms) + ["best"]
    out = []
    n = len(cells)
    if not n:
        return "no cells\n"
    show = [x for x in ("oldbin", "old", "new", "all", "clair", "best") if x in arms]
    out.append("%d cells; kill round of the gauntlet deck (16 = no kill by 15). Lower = the attacker did better." % n)
    out.append("shift vs `none` (bodies never block) and vs `clair` (the attacker's clairvoyant declaration):")
    for arm in show:
        dn = [c["k"][arm] - c["k"]["none"] for c in cells]
        dc = [c["k"][arm] - c["k"]["clair"] for c in cells]
        db = [c["k"][arm] - c["k"]["best"] for c in cells]
        out.append("  %-7s vs none %+.3f   vs clair %+.3f   vs best %+.3f   (later than best in %d cells, by >1 round "
                   "in %d)" % (arm, sum(dn) / n, sum(dc) / n, sum(db) / n, sum(1 for x in db if x > 0),
                               sum(1 for x in db if x > 1)))

    def share(lst, arm):
        ka = sum(c["k"]["all"] for c in lst)
        kc = sum(c["k"]["best"] for c in lst)
        kx = sum(c["k"][arm] for c in lst)
        return None if ka == kc else (ka - kx) / (ka - kc)

    def fmt(x):
        return "  n/a" if x is None else "%5.2f" % x
    out.append("share of the clairvoyant gain recovered, relative to attack-all ((all - X) / (all - best)); best = the "
               "earliest kill any arm found (clair is a greedy round-by-round sweep):")
    out.append("  overall: " + "  ".join("%s %s" % (arm, fmt(share(cells, arm))) for arm in show if arm not in ("all", "best")))
    by = defaultdict(list)
    for c in cells:
        by[c["deck"]].append(c)
    out.append("per gauntlet deck: cells; mean kill round none | " + " | ".join(show)
               + "; share recovered " + " / ".join(x for x in show if x not in ("all", "clair", "best")))
    for dk, lst in sorted(by.items()):
        m = lambda arm: sum(c["k"][arm] for c in lst) / len(lst)  # noqa: E731
        out.append("  %-14s %2d  %5.2f | %s ; %s" % (
            dk, len(lst), m("none"), " | ".join("%5.2f" % m(arm) for arm in show),
            " / ".join(fmt(share(lst, arm)) for arm in show if arm not in ("all", "clair", "best"))))
    out.append("grind: games whose attacker sent a threatened creature on 3+ consecutive rounds:")
    for arm in ("old", "new", "all", "clair"):
        if arm in arms:
            g = [c["grind"].get(arm, 0) for c in cells]
            out.append("  %-6s %3d of %d (longest run %d)" % (arm, sum(1 for x in g if x >= 3), n, max(g) if g else 0))
    pc = sum(c["pump"]["combats"] for c in cells)
    pp = sum(c["pump"]["pumped"] for c in cells)
    pd = sum(c["pump"]["differs"] for c in cells)
    out.append("pump census (arms old / new / all, real-game combats with a block declaration step under the rule):")
    out.append("  combats %d; an instant-speed pump changed an attacker before blocks in %d; the rule's declaration "
               "on the unpumped board differs in %d" % (pc, pp, pd))
    for dk, lst in sorted(by.items()):
        p1 = sum(c["pump"]["pumped"] for c in lst)
        if p1:
            out.append("    %-14s pumped %d, differs %d" % (dk, p1, sum(c["pump"]["differs"] for c in lst)))
    cpu = {arm: sum((c["cpu"].get(arm) or 0) for c in cells) for arm in arms if arm not in ("clair", "best")}
    out.append("cpu ms per arm (wave 0): " + ", ".join("%s %d" % (k, v) for k, v in cpu.items()))
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    main()
