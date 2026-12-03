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


def pool(R, N, arms):
    jobs = []
    for arm in arms:
        with open(os.path.join(R, "%s_pass%d" % (arm, N), "manifest.json")) as f:
            for j in json.load(f)["jobs"]:
                j = dict(j)
                j["name"] = pre(arm) + j["name"]
                jobs.append(j)
    out = os.path.join(R, "pass%d" % N)
    os.makedirs(out, exist_ok=True)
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
        tot = float(sum(max(1, j.get("weight", 0)) for j in L)) or 1.0
        order, hi, cum = [], 0, 0.0
        for j in L:
            while hi < len(H) and (hi + 0.5) * tot / len(H) <= cum:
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
    with open(os.path.join(out, "manifest.json"), "w") as f:
        json.dump({"jobs": jobs}, f, indent=1)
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
    {"pool": pool, "split": split}[cmd](R, N, arms)
