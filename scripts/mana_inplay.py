#!/usr/bin/env python3
"""IN-PLAY measurement of the mana-redesign spike's prototype A (MTG_MANA_SOLVER_PLAY; src/ai/manasolve/Play.h).

ONE pooled `mtg --batch`: every deck x {lever off, lever on} as per-job heurarm arms ("flags"), on the SAME held-out
seeds / game indices, so the arms pair game for game. Each game prints a `[mana-play]` line
(MTG_MANA_SOLVER_PLAY_STATS=1): thread CPU, win turn, a final-state fingerprint, and (lever on) the gate / consider
counters. The report: per deck CPU and wall, wins and avg win turn (+- se), games whose play changed, the
slower / faster split, and the solver counters (with --audit: the downstream-waste counts).

  python3 scripts/mana_inplay.py --name ip1 --games 300 [--decks sea,jumbo,...] [--audit] [--bin <mtg>]
"""
import argparse, json, math, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRIMARY_BUILD = "/workspaces/MagicDeckTester/build"
DECKS = {
    "sea": "Sea Creatures", "jumbo": "Jumbo Cactuar", "elves": "Elves", "niv": "NivMizzetCombo",
    "edf": "Eldrazi Displacer Flicker", "aa": "Accomplished Alchemist",
}
LINE = re.compile(r"^\[mana-play\] (.*)$")
JOBLINE = re.compile(r"^(?P<job>\S+): played=(?P<played>\d+) avg=(?P<avg>\S+) digest=(?P<digest>\S+) ms=(?P<ms>\d+)"
                     r" units=(?P<units>\d+) cpu=(?P<cpu>\d+)")


def slug(s):
    return re.sub(r"[^A-Za-z0-9]", "", s)


def parse_kv(s):
    out = {}
    for tok in s.split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            out[k] = v
    return out


def mean_se(xs):
    n = len(xs)
    if n == 0:
        return float("nan"), float("nan")
    m = sum(xs) / n
    if n < 2:
        return m, float("nan")
    var = sum((x - m) ** 2 for x in xs) / (n - 1)
    return m, math.sqrt(var / n)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--name", required=True)
    ap.add_argument("--games", type=int, default=300)
    ap.add_argument("--decks", default=",".join(DECKS))
    ap.add_argument("--gi0", type=int, default=950000)
    ap.add_argument("--threads", type=int, default=os.cpu_count())
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "Release", "mtg"))
    ap.add_argument("--audit", action="store_true", help="MTG_MANA_SOLVER_PLAY_AUDIT=1 (downstream-waste counts)")
    ap.add_argument("--arms", default="off,on")
    ap.add_argument("--env", action="append", default=[], help="KEY=VALUE for both arms")
    ap.add_argument("--report-only", action="store_true")
    args = ap.parse_args()
    keys = args.decks.split(",")
    scratch = os.path.join(PRIMARY_BUILD, "scratch", "mana-proto-a", "inplay", args.name)
    out_dir = os.path.join(ROOT, "logs", "mana-proto-a", "inplay", args.name)
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(out_dir, exist_ok=True)
    arms = args.arms.split(",")
    jobs = []
    for k in keys:
        d = DECKS[k]
        for arm in arms:
            jobs.append({"name": "%s-%s" % (slug(d), arm), "deck": "decks/%s/%s.cod" % (d, d),
                         "profile": "decks/%s/%s.profile.json" % (d, d), "games": args.games,
                         "seed": args.gi0, "game_index": args.gi0,
                         "flags": {"MTG_MANA_SOLVER_PLAY": arm == "on"}})
    mpath = os.path.join(scratch, "manifest.json")
    outp, errp = os.path.join(scratch, "batch.out"), os.path.join(scratch, "batch.err")
    if not args.report_only:
        json.dump({"jobs": jobs}, open(mpath, "w"), indent=1)
        env = dict(os.environ, MTG_MANA_SOLVER_PLAY_STATS="1", MTG_PGO="0")
        if args.audit:
            env["MTG_MANA_SOLVER_PLAY_AUDIT"] = "1"
        for kv in args.env:
            a, b = kv.split("=", 1)
            env[a] = b
        with open(outp, "w") as so, open(errp, "w") as se:
            rc = subprocess.run([args.bin, "--batch", mpath, "--threads", str(args.threads)], cwd=ROOT, env=env,
                                stdout=so, stderr=se).returncode
        print("batch rc=%d" % rc)
    games, jobline = {}, {}
    for ln in open(errp, errors="replace"):
        m = LINE.match(ln.strip())
        if m:
            kv = parse_kv(m.group(1))
            games[(kv["job"], int(kv["ggi"]))] = kv
    for ln in open(outp, errors="replace"):
        m = JOBLINE.match(ln.strip())
        if m:
            jobline[m.group("job")] = m.groupdict()

    def site(kv, s):
        v = kv.get(s)
        return [int(x) for x in v.split("/")] if v else []

    rep = ["# Prototype A in play: `%s`\n\n" % args.name,
           "%d games per deck per arm, seeds/game indices from %d, play settings, binary `%s`%s.\n\n"
           % (args.games, args.gi0, args.bin, ", AUDIT on" if args.audit else "")]
    rep.append("| deck | arm | games | CPU s | CPU vs off | wall s (job ms) | won | avg win turn +- se | play changed | "
               "slower / faster (win turn) | paired d(turn) +- se |\n|---|---|---|---|---|---|---|---|---|---|---|\n")
    counters = []
    for k in keys:
        d = DECKS[k]
        base = None
        per_arm = {}
        for arm in arms:
            jn = "%s-%s" % (slug(d), arm)
            g = {gi: kv for (j, gi), kv in games.items() if j == jn}
            per_arm[arm] = g
        off = per_arm.get("off", {})
        for arm in arms:
            jn = "%s-%s" % (slug(d), arm)
            g = per_arm[arm]
            cpu = sum(int(kv["game_ns"]) for kv in g.values()) / 1e9
            wts = [int(kv["wt"]) for kv in g.values()]
            won = [w for w in wts if w > 0]
            m, se = mean_se(won)
            jl = jobline.get(jn, {})
            wall = int(jl.get("ms", 0)) / 1000.0
            if arm == "off":
                base = cpu
                rep.append("| %s | off | %d | %.1f | -- | %.1f | %d | %.3f +- %.3f | -- | -- | -- |\n"
                           % (d, len(g), cpu, wall, len(won), m, se))
                continue
            changed = slower = faster = 0
            diffs = []
            for gi, kv in g.items():
                o = off.get(gi)
                if o is None:
                    continue
                if kv["fp"] != o["fp"] or kv["wt"] != o["wt"]:
                    changed += 1
                a, b = int(o["wt"]), int(kv["wt"])
                if a > 0 and b > 0:
                    diffs.append(b - a)
                if (b <= 0 < a) or (a > 0 and b > a):
                    slower += 1
                elif (a <= 0 < b) or (b > 0 and a > b):
                    faster += 1
            dm, dse = mean_se(diffs)
            rep.append("| %s | on | %d | %.1f | %+.1f%% | %.1f | %d | %.3f +- %.3f | %d | %d / %d | %+.3f +- %.3f |\n"
                       % (d, len(g), cpu, 100.0 * (cpu / base - 1.0) if base else float("nan"), wall, len(won), m, se,
                          changed, slower, faster, dm, dse))
            for s in ("gate", "consider"):
                tot = None
                for kv in g.values():
                    c = site(kv, s)
                    if not c:
                        continue
                    tot = c if tot is None else [x + y for x, y in zip(tot, c)]
                if tot:
                    counters.append((d, s, tot))
    rep.append("\nCPU = the sum of per-game thread CPU (the `[mana-play]` game_ns); wall = the batch's per-job ms "
               "(pooled, so only indicative). play changed = final-state fingerprint or win turn differs from the "
               "off arm on the same game. slower = a later win or a lost win; paired d(turn) over games both arms "
               "won (on - off).\n\n")
    if counters:
        audit = any(len(t) > 6 for _, _, t in counters)
        rep.append("| deck | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of on-arm CPU"
                   + (" | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays"
                      if audit else "") + " |\n|---|---|---|---|---|---|---|---|---" + ("|---|---|---" if audit else "") + "|\n")
        for d, s, t in counters:
            cpu_on = sum(int(kv["game_ns"]) for (j, gi), kv in games.items() if j == "%s-on" % slug(d)) / 1e9
            row = "| %s | %s | %d | %d | %d | %d | %d | %.1f | %.1f%%" % (d, s, t[0], t[1], t[2], t[3], t[4], t[5] / 1e9,
                                                                        100.0 * t[5] / 1e9 / cpu_on if cpu_on else 0)
            if audit and len(t) > 6:
                row += " | %d | %d | %d" % (t[6], t[7], t[8])
            rep.append(row + " |\n")
    open(os.path.join(out_dir, "report.md"), "w").write("".join(rep))
    print("".join(rep))


if __name__ == "__main__":
    main()
