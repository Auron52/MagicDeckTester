#!/usr/bin/env python3
"""THE DUEL CENSUS TIER -- the standing duel regression route (docs/design/duel-census-tier.md; USER X-3, 2026-12-26).

Each subject deck of test/duel_census_tier.json plays every small-set deck in both seats on fixed seeds, in ONE pooled
`mtg --batch`. Per game the fingerprint is (winner, round, a_digest, b_digest); the digests fold every real decision
of both sides, response windows included (the response digest, section 2). The flow mirrors test/regression.sh:

  duel_census.py manifest [--subjects X,Y] [--with-yardstick] [--out PATH]   write the pooled manifest (no run)
  duel_census.py run      [--resume] [--threads N] [--run-dir D]   play the tier (a BIG job: the parent runs it, one
                                                        at a time), verify it, write test/results/duel_census.json and
                                                        compare it with the ground truth test/duel_census_gt.json.
                                                        --resume (pass it on EVERY launch): resumable and preemptible --
                                                        the snapshot runs as mtg.kab (SIGTERMed by a burst's pause_k),
                                                        a preempted run exits 143, the next --resume continues it
  duel_census.py report   [--run-dir D]                 re-print the comparison of the last run with the ground truth
  duel_census.py accept   [--run-dir D]                 promote the last INSPECTED run to ground truth (never
                                                        hand-edit the GT, never re-run to regenerate it) and snapshot
                                                        its binary, cards and decks as the triage's OLD arm
  duel_census.py cost     [--run-dir D] [--refill] [--deck X]   the cost table / the 3x-vs-yardstick admission check

Exit codes: 0 = run verified and identical to GT (or the command succeeded); 3 = verified but play MOVED (triage it:
scripts/duel_census_triage.py); 1 = the run failed its gate (missing results, a crash, an abort); 2 = usage;
143 = preempted (mtg.kab got SIGTERM): nothing is finished, run again with --resume.
"""
import argparse
import collections
import datetime
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

SPEC = ROOT / "test" / "duel_census_tier.json"
GT = ROOT / "test" / "duel_census_gt.json"
RESULTS = ROOT / "test" / "results" / "duel_census.json"
COST = ROOT / "test" / "duel_census_cost.json"
RUN_DIR = ROOT / "build" / "duel_census" / "run"        # the build volume: recreatable scratch


def _primary_root():
    """The primary checkout (the common .git's parent). Its build/ is the shared build volume, so an accepted baseline
    written from one worktree is found from every other one (a worktree's own build/ is a per-worktree directory)."""
    try:
        common = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                                capture_output=True, text=True).stdout.strip()
        if common:
            return Path(common).parent
    except OSError:
        pass
    return ROOT


# The accepted runs' snapshots (binary, cards, decks, traces): the triage's OLD arm. One directory per accepted
# (binary, spec), named in the GT's meta.baseline_dir; shared by every worktree of this clone (the build volume).
BASELINES_ROOT = _primary_root() / "build" / "duel_census" / "baselines"
BASELINE_DIR = ROOT / "build" / "duel_census" / "baseline"   # legacy (pre-keyed) location; read as a fallback only
REPORT_DIR = ROOT / "logs" / "duel_census"                    # summaries back on the host drive
PREFIX = "DCT"
KAB = "mtg.kab"           # the snapshot binary's name: preemptible by comm (pause_k / bigq SIGTERM "mtg.kab")
RESUMABLE = "resumable.json"   # written at a resumable launch: what a --resume must match to continue the run dir
PREEMPTED = 143                # exit code when mtg was SIGTERMed: no batch.DONE, no finish (the queue resumes the run)
JOB = re.compile(r"^(DCT)__([^_]+)__([^_]+)__(\d+)$")
DUEL_LINE = re.compile(r"^\[duel\] ")


# ---------------------------------------------------------------- the manifest
def load_spec(path=SPEC):
    spec = json.loads(Path(path).read_text())
    if spec.get("format") != "duel-census-tier-1":
        raise SystemExit(f"{path}: unknown tier format {spec.get('format')!r}")
    slots = [d["slot"] for d in spec["decks"].values()]
    if len(slots) != len(set(slots)):
        raise SystemExit(f"{path}: two decks share a seed slot")
    for name in list(spec["small_set"]) + list(spec["subjects"]):
        if name not in spec["decks"]:
            raise SystemExit(f"{path}: {name} is not in decks")
        if "_" in name:
            raise SystemExit(f"{path}: deck short name {name!r} must not contain '_' (job names split on '__')")
    return spec


def ordered_pairs(spec, subjects=None):
    """Every ordered (A, B): a subject against each small-set deck, both seats, each unordered pair once."""
    subjects = spec["subjects"] if subjects is None else subjects
    seen = set()
    for s in subjects:
        for o in spec["small_set"]:
            if o == s or frozenset((s, o)) in seen:
                continue
            seen.add(frozenset((s, o)))
            yield (s, o)
            yield (o, s)


def deck_seed(spec, name, deal):
    return spec["seed_base"] + 1000 * spec["decks"][name]["slot"] + deal


def make_job(spec, a, b, deal, deck_root=None):
    """One census game. deck_root: where the deck/profile paths resolve (default: relative to the checkout)."""
    def path(p):
        return str(Path(deck_root) / p) if deck_root else p
    da, db = spec["decks"][a], spec["decks"][b]
    gi = spec["game_index_base"] + deal
    duel = dict(spec["duel"])
    duel.update({"deck": path(db["deck"]), "profile": path(db["profile"]), "seed": deck_seed(spec, b, deal),
                 "game_index": gi})
    job = {"name": f"{PREFIX}__{a}__{b}__{deal:02d}", "deck": path(da["deck"]), "profile": path(da["profile"]),
           "games": 1, "max_turns": spec["max_turns"], "seed": deck_seed(spec, a, deal), "game_index": gi,
           "budget_ms": spec["budget_ms"], "duel": duel, "weight": 40000, "same_seed_inflight": 0}
    check_job_flags(job)
    return job


def check_job_flags(job):
    """Per-side levers belong INSIDE the duel object: a top-level a_flags / b_flags was silently ignored (2026-12-26)."""
    for key in job:
        if key in ("a_flags", "b_flags") or (key.endswith("_flags") and key != "flags"):
            raise ValueError(f"job {job.get('name')}: per-side flags {key!r} must go inside the job's \"duel\" object")


def build_manifest(spec, subjects=None, with_yardstick=False, deck_root=None):
    pairs = list(ordered_pairs(spec, subjects))
    if with_yardstick:
        ya, yb = spec["cost"]["yardstick"]
        for p in ((ya, yb), (yb, ya)):
            if p not in pairs:
                pairs.append(p)
    jobs = [make_job(spec, a, b, d, deck_root) for a, b in pairs for d in range(spec["deals"])]
    return {"jobs": jobs}


# ---------------------------------------------------------------- results
def parse_duel_lines(batch_err):
    rows = collections.defaultdict(list)
    if Path(batch_err).exists():
        for line in open(batch_err, errors="replace"):
            if DUEL_LINE.match(line):
                f = dict(re.findall(r"(\w+)=(\S+)", line))
                if "job" in f:
                    rows[f["job"]].append(f)
    return rows


def game_record(f):
    rec = {"winner": f.get("winner"), "round": int(f.get("round", 0)), "a_digest": f.get("a_digest"),
           "b_digest": f.get("b_digest"), "a_play": f.get("a_play")}
    for k in ("a_rdigest", "b_rdigest"):
        if k in f:
            rec[k] = f[k]
    return rec


def sides(job):
    m = JOB.fullmatch(job)
    return (m[2], m[3], int(m[4])) if m else (None, None, None)


def outcome_for(rec, seat):
    """'W' / 'L' / 'N' (no result: unresolved, draw, abandoned) for the deck in `seat` ('A' or 'B')."""
    w = rec.get("winner")
    if w not in ("A", "B"):
        return "N"
    return "W" if w == seat else "L"


def summarise(games):
    """Per ordered pairing: games, A wins, B wins, no-result, mean round, and a digest over the games' fingerprints."""
    by = collections.defaultdict(list)
    for job, rec in games.items():
        a, b, _ = sides(job)
        if a:
            by[f"{a}__{b}"].append((job, rec))
    out = {}
    for key, rows in sorted(by.items()):
        rows.sort()
        h = hashlib.sha256()
        for job, r in rows:
            h.update(f"{job} {r['winner']} {r['round']} {r['a_digest']} {r['b_digest']}\n".encode())
        out[key] = {"games": len(rows), "a_wins": sum(r["winner"] == "A" for _, r in rows),
                    "b_wins": sum(r["winner"] == "B" for _, r in rows),
                    "no_result": sum(r["winner"] not in ("A", "B") for _, r in rows),
                    "mean_round": round(sum(r["round"] for _, r in rows) / len(rows), 3),
                    "digest": h.hexdigest()[:16]}
    return out


def changed(old, new):
    """The games whose fingerprint moved (or that exist on one side only)."""
    keys = ("winner", "round", "a_digest", "b_digest")
    moved = []
    for job in sorted(set(old) | set(new)):
        o, n = old.get(job), new.get(job)
        if o is None or n is None or any(o.get(k) != n.get(k) for k in keys):
            moved.append(job)
    return moved


def transitions(old, new, jobs):
    """Per moved game, each deck's own result old -> new (W/L/N), so 'win -> loss for deck X' reads directly."""
    rows = []
    for job in jobs:
        a, b, deal = sides(job)
        o, n = old.get(job), new.get(job)
        for deck, seat in ((a, "A"), (b, "B")):
            ro = outcome_for(o, seat) if o else "-"
            rn = outcome_for(n, seat) if n else "-"
            rows.append({"job": job, "deck": deck, "seat": seat, "old": ro, "new": rn,
                         "old_round": o["round"] if o else None, "new_round": n["round"] if n else None,
                         "result_changed": ro != rn})
    return rows


def compare_text(old_doc, new_doc):
    old, new = old_doc.get("games", {}), new_doc.get("games", {})
    lines = []
    so, sn = summarise(old), summarise(new)
    lines.append(f"{'pairing':<20} {'A wins':>10} {'B wins':>10} {'mean round':>14}  games moved  status")
    for key in sorted(set(so) | set(sn)):
        po, pn = so.get(key), sn.get(key)
        jobs = [j for j in changed(old, new) if j.startswith(f"{PREFIX}__{key}__")]
        status = "OK" if po and pn and po["digest"] == pn["digest"] else ("NEW" if not po else "GONE" if not pn else "MOVED")
        fmt = lambda p, k: "-" if p is None else str(p[k])
        lines.append(f"{key:<20} {fmt(po, 'a_wins'):>4} -> {fmt(pn, 'a_wins'):<3} {fmt(po, 'b_wins'):>4} -> "
                     f"{fmt(pn, 'b_wins'):<3} {fmt(po, 'mean_round'):>6} -> {fmt(pn, 'mean_round'):<6} "
                     f"{len(jobs):>6}       {status}")
    moved = changed(old, new)
    per_deck = collections.defaultdict(lambda: [0, 0, 0, 0])   # old wins, new wins, win->loss, loss->win
    for t in transitions(old, new, list(set(old) | set(new))):
        d = per_deck[t["deck"]]
        d[0] += t["old"] == "W"
        d[1] += t["new"] == "W"
        d[2] += t["old"] == "W" and t["new"] != "W"
        d[3] += t["old"] != "W" and t["new"] == "W"
    lines.append("")
    lines.append(f"{'deck':<10} {'wins old -> new':>16} {'win->not-win':>13} {'not-win->win':>13}")
    for deck in sorted(per_deck):
        o, n, wl, lw = per_deck[deck]
        lines.append(f"{deck:<10} {o:>7} -> {n:<6} {wl:>13} {lw:>13}")
    lines.append("")
    lines.append(f"games moved: {len(moved)} of {len(new)}")
    for t in transitions(old, new, moved):
        if t["result_changed"]:
            lines.append(f"  RESULT {t['job']} {t['deck']} ({t['seat']}): {t['old']} -> {t['new']} "
                         f"(round {t['old_round']} -> {t['new_round']})")
    play_only = [j for j in moved if not any(t["result_changed"] for t in transitions(old, new, [j]))]
    if play_only:
        lines.append(f"  play changed, result unchanged: {len(play_only)}: {', '.join(play_only[:12])}"
                     + (" ..." if len(play_only) > 12 else ""))
    if moved:
        lines.append("")
        lines.append("NEXT: triage every moved game (win->loss first; USER X-3b: every behaviour change gets a verdict):")
        lines.append("  python3 scripts/duel_census_triage.py packets     # divergence packets, old GT trace vs new trace")
        lines.append("  python3 scripts/duel_census_triage.py judge-manifest   # new-vs-old binary games (a run for the parent)")
    return "\n".join(lines), moved


def baseline_dir():
    """The accepted GT's snapshot directory (the triage's OLD arm): meta.baseline_dir when it exists, else legacy."""
    if GT.exists():
        b = json.loads(GT.read_text()).get("meta", {}).get("baseline_dir")
        if b and Path(b).exists():
            return Path(b)
    return BASELINE_DIR


def wire_protocol(binary):
    """The duel wire protocol version a binary speaks (`mtg --version` -> "protocol"); None if it cannot say.
    Two builds meet over the split (opponent_bin) only when these are equal (docs/design/duel-protocol-v1.md)."""
    try:
        out = subprocess.run([str(binary), "--version"], capture_output=True, text=True).stdout
        return json.loads(out.strip().splitlines()[-1]).get("protocol")
    except (OSError, ValueError, IndexError):
        return None


# ---------------------------------------------------------------- provenance
def git(*args):
    return subprocess.run(["git", "-C", str(ROOT), *args], capture_output=True, text=True).stdout.strip()


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def snapshot_inputs(spec, run_dir, binary):
    """Copy what the run plays with into the run dir (the build volume): the binary, cards.json and every tier deck's
    folder. accept promotes it to BASELINES_ROOT/<key> (GT meta.baseline_dir), the triage's OLD arm, so an old engine can be run long after HEAD moved."""
    snap = Path(run_dir) / "inputs"
    if snap.exists():
        shutil.rmtree(snap)
    (snap / "src" / "cards" / "data").mkdir(parents=True)
    # The run executes `mtg.kab`: the comm name burst_build_v2.sh's pause_k (and the bigq runner) SIGTERM to preempt
    # the one big job. `mtg` is a hard link to the same bytes, for the triage and the route check.
    shutil.copy2(binary, snap / KAB)
    os.link(snap / KAB, snap / "mtg")
    shutil.copy2(ROOT / "src" / "cards" / "data" / "cards.json", snap / "src" / "cards" / "data" / "cards.json")
    for d in spec["decks"].values():
        folder = Path(d["deck"]).parent
        dest = snap / folder
        if not dest.exists():
            shutil.copytree(ROOT / folder, dest, symlinks=True)
    return snap


# ---------------------------------------------------------------- commands
def cmd_manifest(args):
    spec = load_spec(args.spec)
    subjects = args.subjects.split(",") if args.subjects else None
    m = build_manifest(spec, subjects, args.with_yardstick, args.deck_root)
    text = json.dumps(m, indent=1) + "\n"
    if args.out:
        Path(args.out).parent.mkdir(parents=True, exist_ok=True)
        Path(args.out).write_text(text)
        print(f"wrote {args.out}: {len(m['jobs'])} jobs")
    else:
        sys.stdout.write(text)
    return 0


def verify_run(spec, manifest, run_dir, subjects=None, with_yardstick=False):
    import verify_duel_small_set_census as v
    subjects = spec["subjects"] if subjects is None else subjects
    pairs = set(ordered_pairs(spec, subjects))
    if with_yardstick:
        ya, yb = spec["cost"]["yardstick"]
        pairs |= {(ya, yb), (yb, ya)}
    decks = set(spec["small_set"]) | set(subjects)
    return v.check(manifest["jobs"], Path(run_dir), decks=decks, pairs=pairs, job_re=JOB, base_arm=PREFIX)


def collect(spec, manifest, run_dir, binary_meta):
    rows = parse_duel_lines(Path(run_dir) / "batch.err")
    games = {}
    cpu = {}
    for job in manifest["jobs"]:
        r = rows.get(job["name"])
        if r and len(r) == 1:
            games[job["name"]] = game_record(r[0])
            cpu[job["name"]] = int(r[0].get("a_cpu_ms", 0)) + int(r[0].get("b_cpu_ms", 0))
    return {"format": "duel-census-results-1", "meta": binary_meta, "games": games,
            "pairings": summarise(games), "cpu_ms": cpu}


def cmd_run(args):
    """Play the tier. With --resume (the queue passes it on EVERY launch, the first included): mtg writes per-game
    partials and a continuation reuses every finished game; a run dir from a resumable launch is continued when its
    manifest matches (no rmtree, no re-snapshot: the snapshot binary IS the run's engine), otherwise replaced. A
    SIGTERM to mtg.kab (a preemption) exits PREEMPTED (143) without batch.DONE or finish."""
    from engine_bin import engine_bin, kind, pgo_ensure
    spec = load_spec(args.spec)
    run_dir = Path(args.run_dir)
    subjects = args.subjects.split(",") if args.subjects else None
    manifest = build_manifest(spec, subjects, args.with_yardstick)
    mtext = json.dumps(manifest, indent=1) + "\n"
    rfile = run_dir / RESUMABLE
    cont = False
    if args.resume and rfile.exists() and (run_dir / "manifest.json").exists() and (run_dir / "inputs" / KAB).exists():
        r = json.loads(rfile.read_text())
        same = (run_dir / "manifest.json").read_text() == mtext and r.get("spec_sha256") == sha256(args.spec)
        snap_ok = sha256(run_dir / "inputs" / KAB) == r.get("binary_sha256")
        if same and snap_ok:
            cont = True
        else:
            print(f"--resume: {run_dir} holds a different run (manifest/spec/snapshot changed): starting it afresh",
                  file=sys.stderr)
    if cont and (run_dir / "batch.DONE").exists():
        print(f"{run_dir}: the run already finished; re-checking it", flush=True)
        meta = json.loads((run_dir / "meta.json").read_text())
        return finish_or_measure(spec, manifest, run_dir, meta)
    if not cont and (run_dir / "batch.DONE").exists() and not args.fresh and not args.resume:
        print(f"{run_dir}/batch.DONE exists: inspect it (report / accept) or pass --fresh to replace the run",
              file=sys.stderr)
        return 2
    if cont:
        meta = json.loads((run_dir / "meta.json").read_text())
        snap = run_dir / "inputs"
        cur = os.path.abspath(os.path.join(str(ROOT), engine_bin("mtg")))
        if os.path.exists(cur) and sha256(cur) != meta.get("binary_sha256"):
            print(f"--resume: NOTE the tree's binary changed since this run started; the run continues on its own "
                  f"snapshot ({meta.get('commit', '?')[:12]}). Start afresh (no --resume) to measure the new one.",
                  file=sys.stderr)
        meta["resumes"] = meta.get("resumes", 0) + 1
    else:
        if run_dir.exists():
            shutil.rmtree(run_dir)
        (run_dir / "logs").mkdir(parents=True)
        (run_dir / "trace").mkdir()
        pgo_ensure()
        binary = os.path.abspath(os.path.join(str(ROOT), engine_bin("mtg")))
        (run_dir / "manifest.json").write_text(mtext)
        snap = snapshot_inputs(spec, run_dir, binary)
        meta = {"commit": git("rev-parse", "HEAD"), "src_tree": git("rev-parse", "HEAD:src"),
                "src_dirty": bool(git("status", "--porcelain", "--untracked-files=no", "--", "src")),
                "binary": binary, "binary_kind": kind(binary), "binary_sha256": sha256(binary),
                "spec_sha256": sha256(args.spec),
                "started_utc": datetime.datetime.utcnow().isoformat(timespec="seconds"),
                "run_dir": str(run_dir), "subjects": subjects, "with_yardstick": args.with_yardstick,
                "resumable": bool(args.resume)}
        if args.resume:
            rfile.write_text(json.dumps({"binary_sha256": meta["binary_sha256"],
                                         "spec_sha256": meta["spec_sha256"]}, indent=1) + "\n")
    (run_dir / "meta.json").write_text(json.dumps(meta, indent=1) + "\n")
    threads = args.threads or len(os.sched_getaffinity(0))
    cmd = [str(snap / KAB), "--batch", str(run_dir / "manifest.json"), "--threads", str(threads),
           "--cards-json", str(snap / "src" / "cards" / "data" / "cards.json"),
           "--game-log-dir", str(run_dir / "logs"), "--game-trace-dir", str(run_dir / "trace")]
    if args.resume:
        cmd.append("--resume")
    print(f"duel census: {len(manifest['jobs'])} games, {threads} threads, {meta['binary_kind']} "
          f"{'(continuing) ' if cont else ''}{snap / KAB}", flush=True)
    mode = "a" if cont else "w"   # a reused game prints no [duel] line again: the streams accumulate across resumes
    with open(run_dir / "batch.out", mode) as out, open(run_dir / "batch.err", mode) as err:
        rc = subprocess.run(cmd, cwd=str(ROOT), stdout=out, stderr=err).returncode
    if rc in (-15, PREEMPTED):
        print(f"duel census: mtg was preempted (SIGTERM); resume with `duel_census.py run --resume` "
              f"(no batch.DONE written)", flush=True)
        return PREEMPTED
    (run_dir / "batch.DONE").write_text(f"rc={rc} head={meta['commit']}\n")
    meta["finished_utc"] = datetime.datetime.utcnow().isoformat(timespec="seconds")
    (run_dir / "meta.json").write_text(json.dumps(meta, indent=1) + "\n")
    return finish_or_measure(spec, manifest, run_dir, meta)


def finish_or_measure(spec, manifest, run_dir, meta):
    subjects, with_y = meta.get("subjects"), meta.get("with_yardstick")
    dedupe_duel_lines(run_dir)
    if subjects is not None or with_y:
        # A cost / admission measurement, not the tier: verified, never compared with or promoted to ground truth.
        errors, summary = verify_run(spec, manifest, run_dir, subjects, with_y)
        print(summary)
        for e in errors:
            print(f"FAIL: {e}")
        print(f"measurement run: next `duel_census.py cost --run-dir {run_dir} --deck <deck>`")
        return 1 if errors else 0
    return finish(spec, manifest, run_dir, meta)


FP_KEYS = ("winner", "round", "a_digest", "b_digest", "a_rdigest", "b_rdigest")


def dedupe_duel_lines(run_dir):
    """A game killed by a preemption after its [duel] line was printed but before its partial was banked is replayed
    on resume and prints a second line. Keep ONE line per job when every copy has the same fingerprint (a faithful
    replay); copies that DIFFER are left for the gate to report (a replay that played differently is a defect).
    The original stream is kept as batch.err.raw."""
    err = Path(run_dir) / "batch.err"
    if not err.exists():
        return 0
    lines = err.read_text(errors="replace").splitlines(keepends=True)
    rows = collections.defaultdict(list)
    for k, line in enumerate(lines):
        if DUEL_LINE.match(line):
            f = dict(re.findall(r"(\w+)=(\S+)", line))
            if "job" in f:
                rows[f["job"]].append((k, tuple(f.get(x) for x in FP_KEYS)))
    drop = set()
    for job, rs in rows.items():
        if len(rs) > 1 and len({fp for _, fp in rs}) == 1:
            drop.update(k for k, _ in rs[:-1])
    if drop:
        shutil.copy2(err, err.with_name("batch.err.raw"))
        err.write_text("".join(l for k, l in enumerate(lines) if k not in drop))
        print(f"duel census: {len(drop)} duplicate [duel] line(s) from replayed games dropped (identical fingerprints)")
    return len(drop)


def finish(spec, manifest, run_dir, meta):
    errors, summary = verify_run(spec, manifest, run_dir)
    res = collect(spec, manifest, run_dir, meta)
    res["verify"] = {"summary": summary, "errors": errors}
    RESULTS.parent.mkdir(parents=True, exist_ok=True)
    RESULTS.write_text(json.dumps(res, indent=1, sort_keys=True) + "\n")
    print(summary)
    for e in errors:
        print(f"FAIL: {e}")
    text, moved = compare_text(json.loads(GT.read_text()) if GT.exists() else {"games": {}}, res)
    REPORT_DIR.mkdir(parents=True, exist_ok=True)
    (REPORT_DIR / "last_report.txt").write_text(summary + "\n" + "\n".join(f"FAIL: {e}" for e in errors)
                                                + "\n\n" + text + "\n")
    print(text)
    if errors:
        return 1
    return 3 if moved else 0


def cmd_report(args):
    if not RESULTS.exists():
        print("no test/results/duel_census.json: run the tier first", file=sys.stderr)
        return 2
    res = json.loads(RESULTS.read_text())
    print(res.get("verify", {}).get("summary", ""))
    for e in res.get("verify", {}).get("errors", []):
        print(f"FAIL: {e}")
    text, moved = compare_text(json.loads(GT.read_text()) if GT.exists() else {"games": {}}, res)
    print(text)
    return 1 if res.get("verify", {}).get("errors") else (3 if moved else 0)


def cmd_accept(args):
    """Promote the last run. Refuses a run that failed its gate, ran a dirty src/, or whose snapshot is missing."""
    if not RESULTS.exists():
        print("no test/results/duel_census.json: run the tier first", file=sys.stderr)
        return 2
    res = json.loads(RESULTS.read_text())
    if res.get("verify", {}).get("errors"):
        print("REFUSED: the last run failed its gate (see `duel_census.py report`)", file=sys.stderr)
        return 1
    meta = res.get("meta", {})
    if meta.get("src_dirty"):
        print("REFUSED: the last run's binary was built from a dirty src/ -- commit, rebuild and re-run", file=sys.stderr)
        return 1
    run_dir = Path(args.run_dir)
    if meta.get("subjects") or meta.get("with_yardstick"):
        print("REFUSED: the last run was a cost measurement, not the tier", file=sys.stderr)
        return 1
    if not (run_dir / "inputs" / "mtg").exists():
        print(f"REFUSED: {run_dir}/inputs is missing (the OLD arm the triage needs)", file=sys.stderr)
        return 1
    doc = {"format": "duel-census-gt-1",
           "_doc": "Duel census tier ground truth: written ONLY by `scripts/duel_census.py accept` (never hand-edit).",
           "meta": dict(meta, accepted_utc=datetime.datetime.utcnow().isoformat(timespec="seconds")),
           "pairings": res["pairings"], "games": res["games"]}
    # The OLD arm for the next triage: binary, cards, decks and traces of exactly this run, on the SHARED build volume
    # (the primary checkout's build/), keyed by (binary, spec) so every worktree and branch finds its own GT's arm.
    base = BASELINES_ROOT / f"{meta.get('binary_sha256', 'nobin')[:16]}-{meta.get('spec_sha256', 'nospec')[:8]}"
    stage = base.with_name(base.name + ".tmp")
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)
    shutil.copytree(run_dir / "inputs", stage / "inputs", symlinks=True)
    if (run_dir / "trace").exists():
        shutil.copytree(run_dir / "trace", stage / "trace")
    for name in ("manifest.json", "meta.json", "batch.err", "batch.out"):
        if (run_dir / name).exists():
            shutil.copy2(run_dir / name, stage / name)
    if base.exists():
        shutil.rmtree(base)
    stage.rename(base)
    doc["meta"]["baseline_dir"] = str(base)
    doc["meta"]["wire_protocol"] = wire_protocol(base / "inputs" / "mtg")
    GT.write_text(json.dumps(doc, indent=1, sort_keys=True) + "\n")
    print(f"accepted {len(res['games'])} games -> {GT.relative_to(ROOT)}; OLD arm -> {base}")
    print("Commit test/duel_census_gt.json with the change that justified it.")
    return 0


def cost_table(spec, games_cpu):
    """Mean CPU ms per census game: per deck (every game it plays, both seats) and the yardstick pairing."""
    per_deck = collections.defaultdict(list)
    yard = []
    ya, yb = spec["cost"]["yardstick"]
    for job, ms in games_cpu.items():
        a, b, _ = sides(job)
        if not a:
            continue
        per_deck[a].append(ms)
        per_deck[b].append(ms)
        if {a, b} == {ya, yb}:
            yard.append(ms)
    if not yard:
        raise SystemExit("the run has no yardstick games: measure with `manifest --with-yardstick`")
    y = sum(yard) / len(yard)
    decks = {d: {"games": len(v), "mean_cpu_ms": round(sum(v) / len(v)), "ratio": round(sum(v) / len(v) / y, 3)}
             for d, v in sorted(per_deck.items())}
    return {"yardstick": f"{ya} vs {yb}", "yardstick_mean_cpu_ms": round(y), "factor": spec["cost"]["factor"],
            "decks": decks}


def cmd_cost(args):
    spec = load_spec(args.spec)
    run_dir = Path(args.run_dir)
    m = json.loads((run_dir / "manifest.json").read_text())
    rows = parse_duel_lines(run_dir / "batch.err")
    cpu = {j["name"]: int(rows[j["name"]][0].get("a_cpu_ms", 0)) + int(rows[j["name"]][0].get("b_cpu_ms", 0))
           for j in m["jobs"] if len(rows.get(j["name"], [])) == 1}
    t = cost_table(spec, cpu)
    t["run"] = str(run_dir)
    for d, r in t["decks"].items():
        flag = "OK" if r["ratio"] <= t["factor"] else "OVER"
        print(f"{d:<10} {r['mean_cpu_ms']:>8} ms/game  {r['ratio']:>6.2f}x yardstick  {flag}")
    print(f"yardstick {t['yardstick']}: {t['yardstick_mean_cpu_ms']} ms/game; limit {t['factor']}x")
    if args.refill:
        COST.write_text(json.dumps(t, indent=1, sort_keys=True) + "\n")
        print(f"wrote {COST.relative_to(ROOT)}")
    if args.deck:
        r = t["decks"].get(args.deck)
        if r is None:
            print(f"{args.deck} played no game in {run_dir}", file=sys.stderr)
            return 2
        return 0 if r["ratio"] <= t["factor"] else 1
    return 0


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--spec", default=str(SPEC))
    sub = p.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("manifest")
    m.add_argument("--subjects")
    m.add_argument("--with-yardstick", action="store_true")
    m.add_argument("--deck-root")
    m.add_argument("--out")
    r = sub.add_parser("run")
    r.add_argument("--threads", type=int, default=0)
    r.add_argument("--run-dir", default=str(RUN_DIR))
    r.add_argument("--fresh", action="store_true", help="replace an existing finished run dir")
    r.add_argument("--resume", action="store_true",
                   help="resumable + preemptible: continue this run dir if it holds the same run (mtg --resume reuses "
                        "finished games); exit 143 without batch.DONE when mtg.kab is SIGTERMed. Pass it on EVERY "
                        "launch, the first included (only a --resume launch writes the per-game partials)")
    r.add_argument("--subjects", help="a cost measurement: only these subjects (not the tier; never compared or accepted)")
    r.add_argument("--with-yardstick", action="store_true", help="add the yardstick pairing (cost measurement)")
    rp = sub.add_parser("report")
    rp.add_argument("--run-dir", default=str(RUN_DIR))
    a = sub.add_parser("accept")
    a.add_argument("--run-dir", default=str(RUN_DIR))
    c = sub.add_parser("cost")
    c.add_argument("--run-dir", default=str(RUN_DIR))
    c.add_argument("--refill", action="store_true")
    c.add_argument("--deck")
    args = p.parse_args(argv)
    return {"manifest": cmd_manifest, "run": cmd_run, "report": cmd_report, "accept": cmd_accept,
            "cost": cmd_cost}[args.cmd](args)


if __name__ == "__main__":
    raise SystemExit(main())
