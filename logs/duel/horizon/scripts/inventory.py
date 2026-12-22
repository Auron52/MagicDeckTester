#!/usr/bin/env python3
"""Inventory of traced duel games: one row per game (job, gi, decks, seat, winner, round, lives, death cause).

Usage: inventory.py OUT.jsonl DIR [DIR ...]   (each DIR holds <job>_gi<g>_duel.json somewhere below it; the manifest is
found by walking up from the trace dir to the first manifest.json that names the job)."""
import json, os, sys, glob, re

def deck_short(p):
    return os.path.basename(os.path.dirname(p)) if p else "?"

def find_manifests(d):
    out = []
    cur = os.path.abspath(d)
    for _ in range(5):
        for m in glob.glob(os.path.join(cur, "manifest*.json")):
            out.append(m)
        cur = os.path.dirname(cur)
    return out

def load_jobs(mpaths):
    jobs = {}
    for m in mpaths:
        try:
            j = json.load(open(m))
        except Exception:
            continue
        for job in j.get("jobs", []):
            if job.get("name") in jobs:
                continue
            jobs[job["name"]] = job
    return jobs

def main():
    out = open(sys.argv[1], "w")
    n = 0
    for d in sys.argv[2:]:
        files = glob.glob(os.path.join(d, "**", "*_duel.json"), recursive=True)
        if not files:
            continue
        tdirs = sorted(set(os.path.dirname(f) for f in files))
        jobs = {}
        for t in tdirs:
            jobs.update(load_jobs(find_manifests(t)))
        for f in files:
            try:
                g = json.load(open(f))
            except Exception:
                continue
            job = g.get("job")
            spec = jobs.get(job, {})
            a = deck_short(spec.get("deck"))
            b = deck_short(spec.get("duel", {}).get("deck"))
            res = g.get("result", {})
            steps = g.get("steps", [])
            # death cause: the last opponent turn's life deltas by kind
            row = dict(file=f, job=job, gi=g.get("gi"), A=a, B=b, winner=res.get("winner"), round=res.get("round"),
                       aLife=res.get("aLife"), bLife=res.get("bLife"),
                       aOnPlay=g.get("sides", {}).get("A", {}).get("onPlay"), nsteps=len(steps),
                       budget=spec.get("duel", {}).get("a_turn_budget_ms"), dataset=d)
            out.write(json.dumps(row) + "\n")
            n += 1
    print("games", n)

main()
