#!/usr/bin/env python3
"""deck_scope_audit.py -- prove that each smoke job reads ONLY its own deck's files (USER 2026-12-04).

scripts/landing_scope.py lets a push-queue lease run `regression.sh --smoke --deck=<list>` when a batch
changes nothing but those decks' files and ground truth. That is sound only if no smoke job reads
another deck's directory. The USER: *"That makes sense, but we need to be really sure they are only
for that deck."* This audit is the check.

    python3 test/deck_scope_audit.py [--manifest test/logs/smoke/manifest.json] [--games 2]
                                     [--jobs N] [--bin build/Release/mtg] [--out build/scratch/deck_scope_audit]

It takes the manifest a FULL smoke run wrote (so the jobs are exactly the tier's: deck, profile, 2HG
settings, depth/budget, ignore_play_profile), shrinks every job to --games games, and runs each one as
its own `mtg --batch` under `strace -f -e trace=%file`. Every path the process touched under decks/
(opens, stats, directory listings) must lie in the job's own deck or profile directory. Run it after
any change to how the engine or the harness finds files. Exit 0 = every job is deck-local; exit 1 =
a violation (landing_scope's deck scope is then NOT safe); exit 2 = usage error.

Paths outside decks/ are summarised (cards.json, caches, ...) but are not violations: they are shared
inputs, and landing_scope already forces a FULL smoke when any gated one changes. One exception is
checked: a cache under ~/.cache/mtg is derived from deck content, so it is reported per job.
"""
import argparse
import json
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DECKS = os.path.join(ROOT, "decks")


def norm(p, cwd):
    if not p:
        return None
    if not os.path.isabs(p):
        p = os.path.join(cwd, p)
    return os.path.normpath(p)


def run_job(job, a, idx):
    j = dict(job)
    j["games"] = a.games
    j.pop("weight", None)
    wd = os.path.join(a.out, "%03d_%s" % (idx, j["name"]))
    os.makedirs(wd, exist_ok=True)
    man = os.path.join(wd, "manifest.json")
    with open(man, "w") as f:
        json.dump({"jobs": [j]}, f)
    trace = os.path.join(wd, "strace.txt")
    cmd = ["strace", "-f", "-qq", "-y", "-s", "4096", "-e", "trace=%file,getdents64", "-o", trace,
           a.bin, "--batch", man, "--threads", "1", "--game-log-dir", os.path.join(wd, "wins")]
    env = dict(os.environ, MTG_BATCH_HEARTBEAT="0", MTG_SLOW_GAME_MS="0")
    env.pop("MTG_JOBSERVER", None)
    r = subprocess.run(cmd, cwd=ROOT, env=env, stdout=open(os.path.join(wd, "out.txt"), "w"),
                       stderr=subprocess.STDOUT)
    allowed = {os.path.normpath(os.path.join(ROOT, os.path.dirname(j[k]))) for k in ("deck", "profile") if j.get(k)}
    touched_decks, listed, other, cache = set(), set(), set(), set()
    with open(trace, errors="replace") as f:
        for line in f:
            sysc = re.match(r'^\d+\s+(\w+)\(', line)
            if not sysc:
                continue
            # Every quoted argument and every -y fd annotation (<abs path>) is a path the call touched.
            quoted = re.findall(r'"([^"]*)"', line)
            if sysc.group(1) == "execve":   # argv/envp are not paths; only the executable is
                quoted = quoted[:1]
            paths = [norm(q, ROOT) for q in quoted] + re.findall(r'<(/[^>]*)>', line)
            for p in filter(None, paths):
                p = os.path.normpath(p)
                if p == DECKS or p.startswith(DECKS + os.sep):
                    touched_decks.add(p)
                    if sysc.group(1) == "getdents64":
                        listed.add(p)
                elif "/.cache/mtg" in p:
                    cache.add(p)
                elif p.startswith(ROOT + os.sep):
                    other.add(os.path.relpath(p, ROOT))
    # A stat/readlink of an ANCESTOR of the deck dir (decks/ itself) is path resolution, not a read of
    # another deck; LISTING it (getdents64) is a read of every deck's name, so that is a violation.
    def inside(p):
        return any(p == d or p.startswith(d + os.sep) for d in allowed)
    def ancestor(p):
        return any(d.startswith(p + os.sep) for d in allowed)
    bad = sorted(p for p in touched_decks if not inside(p) and (p in listed or not ancestor(p)))
    return {"name": j["name"], "rc": r.returncode, "allowed": sorted(os.path.relpath(d, ROOT) for d in allowed),
            "bad": [os.path.relpath(p, ROOT) for p in bad], "n_decks": len(touched_decks),
            "other": sorted(other), "cache": sorted(cache), "dir": wd}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--manifest", default=os.path.join(ROOT, "test/logs/smoke/manifest.json"))
    ap.add_argument("--games", type=int, default=2)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    ap.add_argument("--bin", default=os.path.join(ROOT, "build/Release/mtg"))
    ap.add_argument("--out", default=os.path.join(ROOT, "build/scratch/deck_scope_audit"))
    a = ap.parse_args()
    try:
        jobs = json.load(open(a.manifest))["jobs"]
    except (OSError, ValueError, KeyError) as e:
        print("deck_scope_audit: cannot read %s: %s" % (a.manifest, e), file=sys.stderr)
        return 2
    if not os.access(a.bin, os.X_OK):
        print("deck_scope_audit: no binary at %s" % a.bin, file=sys.stderr)
        return 2
    with ThreadPoolExecutor(max_workers=a.jobs) as ex:
        res = list(ex.map(lambda t: run_job(t[1], a, t[0]), enumerate(jobs)))
    fails = [r for r in res if r["bad"] or r["rc"] != 0 or r["n_decks"] == 0]
    other = sorted({p for r in res for p in r["other"]})
    for r in res:
        tag = "FAIL" if r in fails else "ok  "
        print("%s %-40s rc=%d decks-paths=%d allowed=%s" % (tag, r["name"], r["rc"], r["n_decks"], ",".join(r["allowed"])))
        for p in r["bad"]:
            print("       OUTSIDE ITS DECK: %s" % p)
        if r["rc"] != 0:
            print("       mtg exited %d; see %s" % (r["rc"], r["dir"]))
        if r["n_decks"] == 0:
            print("       touched NOTHING under decks/ -- the trace did not see the deck load; audit is not valid")
    print("\nrepo paths outside decks/ touched by any job (shared inputs; a change to any forces FULL):")
    for p in other:
        print("  " + p)
    caches = sorted({p for r in res for p in r["cache"]})
    if caches:
        print("\ncache paths (deck-derived) touched: %d; see each job's strace.txt" % len(caches))
    print("\n%d jobs, %d failing" % (len(res), len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
