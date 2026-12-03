#!/usr/bin/env python3
"""Pool / split the v4 arms (a, b, c) of one replay pass.

  pool.py pool  <R> <N> <arm> [<arm> ..]   -> <R>/pass<N>/manifest.json: every listed arm's <R>/<arm>_pass<N>/manifest.json,
                                              job names prefixed X<ARM>__ (job names are per key, not per stamp, so two
                                              arms would collide), ONE pooled batch.
  pool.py split <R> <N> <arm> [<arm> ..]   -> each <R>/<arm>_pass<N>/ gets the pooled run's .wins (un-prefixed, symlinks),
                                              batch.out / batch.err (its own lines, prefix stripped; job-less lines kept)
                                              and DONE, so `control_replay.py ingest <R>/<arm>_pass<N>` and
                                              `plan --cost-from` read it as a run of their own.
"""
import json
import os
import re
import sys


def pre(arm):
    return "X%s__" % arm.upper()


def load_quarantine(R):
    """<R>/QUARANTINE.json: [{"arm": "a", "deck": "merfolkturns", "key10": "5e0e63298d", "gi": 16, "why": ..}].
    A RUNAWAY-MEMORY game (2026-12-03: merfolkturns 5e0e63298d gi 16 in arm (a) grows ~1.3 GB/s once its search
    explodes, 24 GB in 40 s played ALONE; it was in flight at all three RSS-cap aborts, passes 1-3). No scheduling can
    play it under the cap, so it is held out of the pooled passes (skip_games: never enqueued) and handled by hand."""
    p = os.path.join(R, "QUARANTINE.json")
    if not os.path.exists(p):
        return []
    with open(p) as f:
        return json.load(f)


def quarantined_gis(q, arm, name, j):
    """-> the quarantined global gis this (un-prefixed) job of `arm` would play."""
    lo = j.get("game_index", 0)
    hi = lo + j["games"] - 1
    skip = set(j.get("skip_games", []))
    out = []
    for e in q:
        if e["arm"] == arm and name.startswith("%s__%s__" % (e["deck"], e["key10"])) and lo <= e["gi"] <= hi \
                and e["gi"] not in skip:
            out.append(e["gi"])
    return sorted(set(out))


def qcount(R, N, arms):
    """print the number of quarantined cells in each arm's <arm>_pass<N>/manifest.json (one number per arm)."""
    q = load_quarantine(R)
    for arm in arms:
        n = 0
        with open(os.path.join(R, "%s_pass%d" % (arm, N), "manifest.json")) as f:
            for j in json.load(f)["jobs"]:
                n += len(quarantined_gis(q, arm, j["name"], j))
        print(n)


def pool(R, N, arms):
    jobs = []
    q = load_quarantine(R)
    held = {}
    for arm in arms:
        held[arm] = 0
        with open(os.path.join(R, "%s_pass%d" % (arm, N), "manifest.json")) as f:
            for j in json.load(f)["jobs"]:
                j = dict(j)
                qg = quarantined_gis(q, arm, j["name"], j)
                if qg:
                    j["skip_games"] = sorted(set(j.get("skip_games", [])) | set(qg))
                    held[arm] += len(qg)
                    if len(j["skip_games"]) >= j["games"]:
                        continue          # nothing left to play in this job
                j["name"] = pre(arm) + j["name"]
                jobs.append(j)
    out = os.path.join(R, "pass%d" % N)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "quarantined.json"), "w") as f:
        json.dump(held, f)
    print("quarantined cells held out: %s" % ", ".join("%s %d" % (a, held[a]) for a in arms))
    # MEMORY INTERLEAVE (2026-12-03, after pass 1 aborted at the 36 GB RSS cap with all 24 workers on arm (a)
    # Merfolk Turns cells, ~1.5 GB a game): the batch takes jobs strictly in weight order and a heavy deck's jobs
    # share a few model weights, so they arrive as one block. Spread the jobs of the memory-heavy decks evenly
    # through the order (every other job keeps its relative LPT order), then re-number the weights by position.
    # Order cannot change a result (each game is seeded by its job). Original weights -> weights_orig.json.
    heavy = [d for d in os.environ.get("POOL_HEAVY", "merfolkturns,extraturns").split(",") if d]
    if heavy:
        orig = {j["name"]: j.get("weight", 0) for j in jobs}
        srt = sorted(jobs, key=lambda j: -j.get("weight", 0))      # stable: manifest order breaks ties
        isheavy = lambda j: j["name"].split("__")[1] in heavy
        H = [j for j in srt if isheavy(j)]
        L = [j for j in srt if not isheavy(j)]
        # Spaced by the CUMULATIVE model cost of the other jobs (a proxy for time), not by job count: the LPT queue
        # ends in thousands of cheap jobs that go by in minutes, so count spacing would start the heavy jobs placed
        # there in a burst.
        # PASS 2 (2026-12-03 21:15) aborted at the cap AGAIN with cost spacing alone: 16 merfolkturns games in flight,
        # 13 of them gi 0 (222 s mean, up to 15 min, ~2 GB each), since their real cost is ~3.8x the model and the long
        # gi 0 games pile up. So (1) every heavy job carries `same_seed_inflight` (the batch runner's per-(deck, seed)
        # in-flight cap, built for exactly this: a hard seed holding gigabytes; parked games wait, the other workers
        # take other work; scheduling only, no result changes), which caps e.g. ALL merfolkturns gi 0 games of every
        # key and arm at N at once; and (2) the heavy jobs are spread over the first POOL_HEAVY_SPAN of the queue
        # only, so the capped serial chains start early instead of forming the tail.
        nseed = int(os.environ.get("POOL_HEAVY_SEED_INFLIGHT", "4"))
        span = float(os.environ.get("POOL_HEAVY_SPAN", "0.5"))
        # PASS 4 ON (2026-12-03): a per-(deck, seed) cap bounds each gi on its own, but merfolkturns has ~20 gi keys,
        # so it does not bound the DECK (pass 1's warning snapshot: 24 merfolkturns games over gi 0/10/14/16 = 27 GB).
        # The runner's only deck-wide lever is the condemnation DRIP: with a "condemn" block whose median rule is off
        # and whose max_game_sec can never fire (1e9 s), every cell stays "unjudged" for the whole run and takes at
        # most `drip` games in flight; nothing is ever condemned or skipped (no clock decides anything: the 1e9 s
        # limit is unreachable). All heavy jobs share ONE cell, so heavy games in flight <= POOL_HEAVY_DRIP, whatever
        # their gi. Every other job is its own cell (no "cell" key), so it is capped at the same drip per JOB, which
        # with tens of thousands of jobs is no constraint. Scheduling only; verified byte-identical .wins
        # (memtest/: plain vs cell manifests). never_condemn_depth -1 so every job's depth (>= 0) is metered.
        drip = int(os.environ.get("POOL_HEAVY_DRIP", "0"))   # OFF from pass 4: the aborts were one runaway game (QUARANTINE.json), not the heavy decks' normal games (merfolkturns gi 0 0.7 GB, snow <= 0.33 GB measured alone)
        for j in H:
            if nseed > 0:
                j["same_seed_inflight"] = nseed
            if drip > 0:
                j["cell"] = "heavy:" + ",".join(heavy)
        tot = float(sum(max(1, j.get("weight", 0)) for j in L)) or 1.0
        order, hi, cum = [], 0, 0.0
        for j in L:
            while hi < len(H) and (hi + 0.5) * span * tot / len(H) <= cum:
                order.append(H[hi]); hi += 1
            order.append(j)
            cum += max(1, j.get("weight", 0))
        order.extend(H[hi:])
        for pos, j in enumerate(order):
            j["weight"] = len(order) - pos
        jobs = order
        with open(os.path.join(out, "weights_orig.json"), "w") as f:
            json.dump(orig, f)
        print("interleaved %d jobs of %s among %d others" % (len(H), ",".join(heavy), len(L)))
    top = {"jobs": jobs}
    if heavy and drip > 0:  # noqa (drip is bound whenever heavy is non-empty)
        top = {"condemn": {"max_game_sec": 1e9, "never_condemn_depth": -1, "drip": drip}, "jobs": jobs}
        print("heavy cell drip %d (max %d heavy games in flight), same_seed_inflight %d" % (drip, drip, nseed))
    with open(os.path.join(out, "manifest.json"), "w") as f:
        json.dump(top, f, indent=1)
    with open(os.path.join(out, "arms.json"), "w") as f:
        json.dump(arms, f)
    print("pass%d: %d jobs from arms %s -> %s/manifest.json" % (N, len(jobs), ",".join(arms), out))


def split(R, N, arms):
    src = os.path.join(R, "pass%d" % N)
    dst = {a: os.path.join(R, "%s_pass%d" % (a, N)) for a in arms}
    tag = re.compile(r'(?:"job":"|job=)X([A-Z])__')
    outs = {a: open(os.path.join(dst[a], "batch.err"), "w") for a in arms}
    up = {a.upper(): a for a in arms}
    with open(os.path.join(src, "batch.err"), errors="replace") as f:
        for line in f:
            m = tag.search(line)
            if not m:
                for o in outs.values():
                    o.write(line)
                continue
            a = up.get(m.group(1))
            if a is None:
                continue
            p = pre(a)
            outs[a].write(line.replace('"job":"' + p, '"job":"').replace("job=" + p, "job="))
    for o in outs.values():
        o.close()
    outs = {a: open(os.path.join(dst[a], "batch.out"), "w") for a in arms}
    with open(os.path.join(src, "batch.out"), errors="replace") as f:
        for line in f:
            hit = False
            for a in arms:
                p = pre(a)
                if line.startswith(p):
                    outs[a].write(line[len(p):])
                    hit = True
                    break
            if not hit:
                for o in outs.values():
                    o.write(line)
    for o in outs.values():
        o.close()
    n = {a: 0 for a in arms}
    for fn in os.listdir(src):
        if not fn.endswith(".wins"):
            continue
        for a in arms:
            p = pre(a)
            if fn.startswith(p):
                link = os.path.join(dst[a], fn[len(p):])
                if os.path.lexists(link):
                    os.unlink(link)
                os.symlink(os.path.join(src, fn), link)
                n[a] += 1
    for a in arms:
        for fn in ("DONE", "launch.txt", "batch.pid"):
            if os.path.exists(os.path.join(src, fn)):
                with open(os.path.join(src, fn)) as f, open(os.path.join(dst[a], fn), "w") as g:
                    g.write(f.read())
    print("pass%d split: %s" % (N, ", ".join("%s %d wins" % (a, n[a]) for a in arms)))


if __name__ == "__main__":
    cmd, R, N, arms = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4:]
    {"pool": pool, "split": split, "qcount": qcount}[cmd](R, N, arms)
