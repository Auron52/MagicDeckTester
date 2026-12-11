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
    "mirror": "Mirrorwing Dragon",
    "goblins": "Goblins", "fungus": "Fungus",
    "midburn": "Midrange Burn", "oneburn": "1 Drop Burn", "rwburn": "Modern RW Burn",
    "beasts": "Beasts", "merturns": "Merfolk Turns", "mazes": "Maze's End", "treefolk": "Treefolk",
}
# Keep the established six-deck comparison as the default; additional mechanism probes are opt-in.
DEFAULT_DECKS = "sea,jumbo,elves,niv,edf,aa"
# Arms: off = today's chains; on = mode 1 (A answers first); aug = AUGMENT (A asked only where today's chains refuse;
# A can only add lines); augd = AUGMENT with the direct route only (no extension DFS).
ARM_FLAGS = {
    "off": {"MTG_MANA_SOLVER_PLAY": False, "MTG_MANA_SOLVER_AUGMENT": False},
    "on": {"MTG_MANA_SOLVER_PLAY": True, "MTG_MANA_SOLVER_AUGMENT": False},
    "aug": {"MTG_MANA_SOLVER_PLAY": False, "MTG_MANA_SOLVER_AUGMENT": True, "MTG_MANA_SOLVER_AUGMENT_EXT": True},
    "augd": {"MTG_MANA_SOLVER_PLAY": False, "MTG_MANA_SOLVER_AUGMENT": True, "MTG_MANA_SOLVER_AUGMENT_EXT": False},
    "augpc": {"MTG_MANA_SOLVER_PLAY": False, "MTG_MANA_SOLVER_AUGMENT": True, "MTG_MANA_SOLVER_AUGMENT_EXT": False,
              "MTG_MANA_PLAN_CERT": True},
    "augideal": {"MTG_MANA_SOLVER_PLAY": False, "MTG_MANA_SOLVER_AUGMENT": True, "MTG_MANA_SOLVER_AUGMENT_EXT": False,
                 "MTG_MANA_PLAN_CERT": True, "MTG_MANA_IDEAL_ORDER": True},
    "augnative": {"MTG_MANA_SOLVER_PLAY": False, "MTG_MANA_SOLVER_AUGMENT": True, "MTG_MANA_SOLVER_AUGMENT_EXT": False,
                  "MTG_MANA_PLAN_CERT": True, "MTG_MANA_IDEAL_ORDER": True, "MTG_MANA_NATIVE_TAIL": True},
}
for arm in ARM_FLAGS.values():
    arm.setdefault("MTG_MANA_IDEAL_ORDER", False)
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


def read_results(scratch):
    # Only a job that finished in its own attempt contributes games. A killed job's partial stderr must not
    # become a deceptively complete comparison when a later attempt reruns the deck.
    indices = sorted(int(m.group(1)) for name in os.listdir(scratch)
                     if (m := re.fullmatch(r"batch\.(\d+)\.out", name)))
    stems = ["batch.%d" % i for i in indices] + ["batch"]
    games, jobline = {}, {}
    for stem in stems:
        outp, errp = [os.path.join(scratch, stem + ext) for ext in (".out", ".err")]
        if not os.path.exists(outp) or not os.path.exists(errp):
            continue
        finished = {}
        for ln in open(outp, errors="replace"):
            m = JOBLINE.match(ln.strip())
            if m:
                finished[m.group("job")] = m.groupdict()
        # A replacement job owns all its games; do not fill a missing metrics line from an older attempt.
        games = {key: value for key, value in games.items() if key[0] not in finished}
        jobline.update(finished)
        for ln in open(errp, errors="replace"):
            m = LINE.match(ln.strip())
            if m:
                kv = parse_kv(m.group(1))
                if kv["job"] in finished:
                    games[(kv["job"], int(kv["ggi"]))] = kv
    return games, jobline


def complete_job(job, games, jobline):
    name = job["name"]
    expected = set(range(job["game_index"], job["game_index"] + job["games"]))
    actual = {gi for (jn, gi) in games if jn == name}
    return actual == expected and int(jobline.get(name, {}).get("played", 0)) == job["games"]


def resolve_decks(selection):
    """Keep existing aliases; ledger selects the canonical measured population through the registry."""
    if selection != "ledger":
        return selection.split(","), {}
    import deck_registry
    registry = deck_registry.discover(os.path.join(ROOT, "decks"))
    keys = sorted(json.load(open(os.path.join(ROOT, "test", "mana_clean.json")))["decks"])
    missing = [k for k in keys if k not in registry]
    if missing:
        raise ValueError("ledger decks missing from registry: " + ", ".join(missing))
    paths = {}
    for k in keys:
        d = registry[k]
        DECKS[k] = os.path.basename(d.dir)
        paths[k] = (os.path.relpath(d.deck_file, ROOT), os.path.relpath(d.profile, ROOT))
    return keys, paths


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--name", required=True)
    ap.add_argument("--games", type=int, default=300)
    ap.add_argument("--decks", default=DEFAULT_DECKS, help="comma-separated aliases, or ledger for every mana-ledger deck")
    ap.add_argument("--gi0", type=int, default=950000)
    ap.add_argument("--threads", type=int, default=os.cpu_count())
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "Release", "mtg"))
    ap.add_argument("--audit", action="store_true", help="MTG_MANA_SOLVER_PLAY_AUDIT=1 (downstream-waste counts)")
    ap.add_argument("--arms", default="off,on")
    ap.add_argument("--env", action="append", default=[], help="KEY=VALUE for both arms")
    ap.add_argument("--report-only", action="store_true")
    ap.add_argument("--resume", action="store_true",
                    help="With the same binary/settings, rerun every arm of any incomplete deck; keep finished decks")
    args = ap.parse_args()
    try:
        keys, paths = resolve_decks(args.decks)
    except ValueError as e:
        ap.error(str(e))
    scratch = os.path.join(PRIMARY_BUILD, "scratch", "mana-proto-a", "inplay", args.name)
    out_dir = os.path.join(ROOT, "logs", "mana-proto-a", "inplay", args.name)
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(out_dir, exist_ok=True)
    arms = args.arms.split(",")
    jobs = []
    for k in keys:
        d = DECKS[k]
        deck_path, profile_path = paths.get(k, ("decks/%s/%s.cod" % (d, d), "decks/%s/%s.profile.json" % (d, d)))
        for arm in arms:
            jobs.append({"name": "%s-%s" % (slug(d), arm), "deck": deck_path,
                         "profile": profile_path, "games": args.games,
                         "seed": args.gi0, "game_index": args.gi0,
                         "flags": ARM_FLAGS[arm]})
    mpath = os.path.join(scratch, "manifest.json")
    outp, errp = os.path.join(scratch, "batch.out"), os.path.join(scratch, "batch.err")
    if args.resume and args.report_only:
        ap.error("--resume and --report-only are mutually exclusive")
    if args.resume or args.report_only:
        saved_jobs = json.load(open(mpath))["jobs"]
        # Historical snapshots predate the default-off ideal lever. Compare its missing value as
        # false, but preserve their exact original flags if a job is resumed on that older binary.
        saved_with_ideal = [dict(j, flags=dict({"MTG_MANA_IDEAL_ORDER": False}, **j["flags"])) for j in saved_jobs]
        if saved_with_ideal != jobs:
            ap.error("arguments do not match the saved manifest; use the original games, decks, arms and seeds")
        jobs = saved_jobs
    if not args.report_only:
        run_jobs, run_manifest = jobs, mpath
        if args.resume:
            prior, finished = read_results(scratch)
            incomplete = {j["deck"] for j in jobs if not complete_job(j, prior, finished)}
            run_jobs = [j for j in jobs if j["deck"] in incomplete]
            if run_jobs:
                i = 0
                while os.path.exists(os.path.join(scratch, "batch.%d.out" % i)):
                    i += 1
                for source, ext in ((outp, ".out"), (errp, ".err")):
                    os.rename(source, os.path.join(scratch, "batch.%d%s" % (i, ext)))
                run_manifest = os.path.join(scratch, "manifest.resume.json")
            print("resume: %d jobs across %d incomplete decks" % (len(run_jobs), len(incomplete)))
        else:
            if os.path.exists(outp):
                ap.error("run already exists; use --resume or choose a new --name")
            json.dump({"jobs": jobs}, open(mpath, "w"), indent=1)
        if run_jobs:
            json.dump({"jobs": run_jobs}, open(run_manifest, "w"), indent=1)
        env = dict(os.environ, MTG_MANA_SOLVER_PLAY_STATS="1", MTG_PGO="0")
        if args.audit:
            env["MTG_MANA_SOLVER_PLAY_AUDIT"] = "1"
        for kv in args.env:
            a, b = kv.split("=", 1)
            env[a] = b
        if run_jobs:
            with open(outp, "w") as so, open(errp, "w") as se:
                rc = subprocess.run([args.bin, "--batch", run_manifest, "--threads", str(args.threads)], cwd=ROOT,
                                    env=env, stdout=so, stderr=se).returncode
            print("batch rc=%d" % rc)
            if rc != 0:
                open(os.path.join(out_dir, "report.md"), "w").write(
                    "# INCOMPLETE: `%s`\n\nBatch exited %d; no quality or CPU conclusion. Resume with the same binary/settings.\n"
                    % (args.name, rc))
                raise SystemExit(rc if rc > 0 else 128 - rc)
    horizons = {j["name"]: int(j.get("max_turns", 8))
                for j in json.load(open(mpath))["jobs"]}  # BatchRunner's default is eight turns.
    games, jobline = read_results(scratch)
    missing = [j["name"] for j in jobs if not complete_job(j, games, jobline)]
    if missing:
        open(os.path.join(out_dir, "report.md"), "w").write(
            "# INCOMPLETE: `%s`\n\nUnfinished jobs: %s. No quality or CPU conclusion.\n" % (args.name, ", ".join(missing)))
        raise SystemExit("incomplete measurement: " + ", ".join(missing))

    def site(kv, s):
        v = kv.get(s)
        return [int(x) for x in v.split("/")] if v else []

    rep = ["# Prototype A in play: `%s`\n\n" % args.name,
           "%d games per deck per arm, seeds/game indices from %d, play settings, binary `%s`%s.\n\n"
           % (args.games, args.gi0, args.bin, ", AUDIT on" if args.audit else "")]
    if any(re.fullmatch(r"batch\.\d+\.out", name) for name in os.listdir(scratch)):
        rep.append("Resumed measurement: only finished jobs contribute; every arm of an incomplete deck was rerun "
                   "together, preserving per-deck CPU comparisons.\n\n")
    baseline_arm = "off" if "off" in arms else arms[0]
    rep.append(f"| deck | arm | games | CPU s | CPU vs {baseline_arm} | search units (M) | budget binds / game | won | avg turns +- se | "
               "play changed | slower / faster (win turn) | paired d(turn) +- se |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n")
    counters, funnels = [], []
    for k in keys:
        d = DECKS[k]
        per_arm = {}
        for arm in arms:
            jn = "%s-%s" % (slug(d), arm)
            per_arm[arm] = {gi: kv for (j, gi), kv in games.items() if j == jn}
        off = per_arm[baseline_arm]
        base = sum(int(kv["game_ns"]) for kv in off.values()) / 1e9 if off else None
        for arm in arms:
            jn = "%s-%s" % (slug(d), arm)
            g = per_arm[arm]
            cpu = sum(int(kv["game_ns"]) for kv in g.values()) / 1e9
            wts = [int(kv["wt"]) for kv in g.values()]
            won = [w for w in wts if w > 0]
            def score(w):
                return w if w > 0 else horizons[jn] + 1
            m, se = mean_se([score(w) for w in wts])
            jl = jobline.get(jn, {})
            units = int(jl.get("units", 0)) / 1e6
            binds = sum(int(kv.get("binds", 0)) for kv in g.values()) / max(1, len(g))
            if arm == baseline_arm:
                rep.append("| %s | %s | %d | %.1f | -- | %.2f | %.0f | %d | %.3f +- %.3f | -- | -- | -- |\n"
                           % (d, arm, len(g), cpu, units, binds, len(won), m, se))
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
                diffs.append(score(b) - score(a))
                if (b <= 0 < a) or (a > 0 and b > a):
                    slower += 1
                elif (a <= 0 < b) or (b > 0 and a > b):
                    faster += 1
            dm, dse = mean_se(diffs)
            rep.append("| %s | %s | %d | %.1f | %+.1f%% | %.2f | %.0f | %d | %.3f +- %.3f | %d | %d / %d | %+.3f +- %.3f |\n"
                       % (d, arm, len(g), cpu, 100.0 * (cpu / base - 1.0) if base else float("nan"), units, binds,
                          len(won), m, se, changed, slower, faster, dm, dse))
            for s_ in ("gate", "consider"):
                tot, rt = None, None
                for kv in g.values():
                    c = site(kv, s_)
                    if c:
                        tot = c if tot is None else [x + y for x, y in zip(tot, c)]
                    r = site(kv, "r" + s_)
                    if r:
                        rt = r if rt is None else [x + y for x, y in zip(rt, r)]
                if tot:
                    counters.append((d, arm, s_, tot, cpu))
                if rt:
                    funnels.append((d, arm, s_, rt, tot))
    rep.append("\nCPU = the sum of per-game thread CPU (the `[mana-play]` game_ns). search units = the job's deterministic "
               "budget units (SearchBudget). budget binds = budget tests that came back binding (budgetbind::t_binds), "
               f"per game. play changed = final-state fingerprint or win turn differs from `{baseline_arm}` on the same game. "
               "slower = a later win or a lost win. Average turns and paired d(turn) include every game, with an "
               "unwon game scored as the job's max_turns+1 (default 9); paired change is arm minus that baseline.\n\n")
    retire_rows = []
    for k in keys:
        for arm in arms:
            name = "%s-%s" % (slug(DECKS[k]), arm)
            rows = [r for (jn, _), r in games.items() if jn == name]
            counts = [site(r, "retire") for r in rows if "retire" in r]
            if counts and sum(c[0] for c in counts):
                fires, tries, ns = (sum(c[i] for c in counts) for i in range(3))
                retire_rows.append((DECKS[k], arm, fires, tries, ns / 1e6, fires / len(rows)))
    if retire_rows:
        rep.append("Outlet retirement extra search: physical executions only (memo hits add nothing), including "
                   "certificate verification; time is steady-clock elapsed, not isolated thread CPU. "
                   "Counters are available in augment mode; unlisted augmented arms used no fallback.\n\n"
                   "| deck | arm | fires | candidate attempts | elapsed ms | fires/game |\n"
                   "|---|---|---:|---:|---:|---:|\n")
        for row in retire_rows:
            rep.append("| %s | %s | %d | %d | %.1f | %.2f |\n" % row)
        rep.append("\n")
    elif any("retire" in row for row in games.values()):
        rep.append("Outlet retirement extra search: zero physical fallback executions across %d instrumented "
                   "augmented games (memo hits add nothing).\n\n"
                   % sum("retire" in row for row in games.values()))
    scaled_rows = []
    for k in keys:
        for arm in arms:
            name = "%s-%s" % (slug(DECKS[k]), arm)
            counts = [site(row, "scaled") for (job, _), row in games.items() if job == name and "scaled" in row]
            if counts and sum(c[0] for c in counts):
                totals = [sum(c[i] for c in counts) for i in range(4)]
                scaled_rows.append((DECKS[k], arm, *totals[:3], totals[3] / 1e6))
    if scaled_rows:
        rep.append("Scaled-source witness validation: repeated queries, accepted witnesses and additional complete "
                   "engine proofs. An existing conditional-bill proof is reused. Time is steady elapsed for the "
                   "additional proofs, not isolated game CPU; these are not distinct lines or live success rates.\n\n"
                   "| deck | arm | queries | accepted | additional proofs | proof elapsed ms |\n"
                   "|---|---|---:|---:|---:|---:|\n")
        for row in scaled_rows:
            rep.append("| %s | %s | %d | %d | %d | %.1f |\n" % row)
        rep.append("\n")
    if counters:
        audit = any(len(t) > 6 for _, _, _, t, _ in counters)
        rep.append("| deck | arm | site | asks | pays | refuses | no verdict | memo hits | solver CPU s | share of arm CPU"
                   + (" | A pays, engine apply drops | ...and A's certificate replays | A refuses, engine apply pays"
                      if audit else "") + " |\n|---|---|---|---|---|---|---|---|---|---" + ("|---|---|---" if audit else "") + "|\n")
        for d, arm, s_, t, cpu in counters:
            row = "| %s | %s | %s | %d | %d | %d | %d | %d | %.1f | %.1f%%" % (d, arm, s_, t[0], t[1], t[2], t[3], t[4], t[5] / 1e9,
                                                                         100.0 * t[5] / 1e9 / cpu if cpu else 0)
            if audit and len(t) > 6:
                row += " | %d | %d | %d" % (t[6], t[7], t[8])
            rep.append(row + " |\n")
    if funnels:
        rep.append("\nRoutes of the memo misses (1 = the order-free bound refused, 2 = paid in the plan's order by the "
                   "direct one-flow route, 3 = paid in an engine-rule reorder, direct, 4 = paid by the choice DFS "
                   "(augment's extension; mode 1's search), 5 = refused after every route, 6 = diagnostic order search):\n\n"
                   "| deck | arm | site | asks | scalar prefilter | memo hits | bound | direct (plan order) | direct (rule order) | DFS / extension | refused | ext CPU s |\n"
                   "|---|---|---|---|---|---|---|---|---|---|---|---|\n")
        for d, arm, s_, r, t in funnels:
            pre = r[7] if len(r) > 8 else 0
            ext = r[8] if len(r) > 8 else r[7]
            rep.append("| %s | %s | %s | %d | %d | %d | %d | %d | %d | %d | %d | %.2f |\n"
                       % (d, arm, s_, t[0] if t else 0, pre, t[4] if t else 0, r[1], r[2], r[3], r[4], r[5], ext / 1e9))
    open(os.path.join(out_dir, "report.md"), "w").write("".join(rep))
    print("".join(rep))


if __name__ == "__main__":
    main()
