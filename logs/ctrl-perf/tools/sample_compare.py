#!/usr/bin/env python3
"""sample_compare.py <arm_a_dir> <arm_b_dir> [--project]

Per-job digest identity between two runs of the same single-game manifest (batch_run.sh output dirs), per-deck
cpu s/game for each arm, and (--project) the pass7 remaining-work projection: games left per deck (pass7 manifest,
skip_games excluded) x the sample's mean cpu s/game for that deck, per arm."""
import collections, json, re, sys

V = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4"
rx = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")


def load(d):
    out = {}
    for l in open(d + "/batch.out"):
        m = rx.match(l)
        if m:
            out[m.group(1)] = dict(avg=m.group(3), digest=m.group(4), ms=int(m.group(5)), units=int(m.group(6)),
                                   cpu=int(m.group(7)) / 1000.0)
    return out


a, b = load(sys.argv[1]), load(sys.argv[2])
common = sorted(set(a) & set(b))
same = [n for n in common if a[n]["digest"] == b[n]["digest"]]
diff = [n for n in common if a[n]["digest"] != b[n]["digest"]]
print("jobs: a=%d b=%d common=%d identical=%d (%.1f%%) differ=%d" % (len(a), len(b), len(common), len(same),
      100.0 * len(same) / max(1, len(common)), len(diff)))
for n in diff:
    print("  DIFFER %s  a: avg=%s units=%d  b: avg=%s units=%d" % (n, a[n]["avg"], a[n]["units"], b[n]["avg"],
          b[n]["units"]))
ua = sum(a[n]["units"] for n in same); ub = sum(b[n]["units"] for n in same)
print("units over identical jobs: a=%d b=%d" % (ua, ub))

deck = lambda n: n.split("__")[1]
ca = collections.defaultdict(list); cb = collections.defaultdict(list)
for n in common:
    ca[deck(n)].append(a[n]["cpu"]); cb[deck(n)].append(b[n]["cpu"])
ta = sum(sum(v) for v in ca.values()); tb = sum(sum(v) for v in cb.values())
print("sample cpu s: a=%.0f b=%.0f  (b/a = %.3f)  mean per game: a=%.2f b=%.2f" % (ta, tb, tb / max(ta, 1e-9),
      ta / max(1, len(common)), tb / max(1, len(common))))
top = sorted(common, key=lambda n: -a[n]["cpu"])[:12]
print("slowest jobs (arm a cpu s -> arm b):")
for n in top:
    print("  %-60s %8.1f -> %8.1f  units=%d" % (n, a[n]["cpu"], b[n]["cpu"], a[n]["units"]))

if "--project" in sys.argv:
    left = collections.Counter()
    for j in json.load(open(V + "/pass7/manifest.json"))["jobs"]:
        left[deck(j["name"])] += j["games"] - len(j.get("skip_games", []))
    pa = pb = 0.0; miss = []
    rows = []
    for d, l in left.items():
        if d not in ca:
            miss.append(d); continue
        ma = sum(ca[d]) / len(ca[d]); mb = sum(cb[d]) / len(cb[d])
        pa += l * ma; pb += l * mb
        rows.append((l * ma, d, l, ma, mb))
    games = sum(left[r[1]] for r in rows)
    print("projection over pass7 remaining (%d games in %d sampled decks of %d; unsampled: %s):" % (games, len(rows), len(left), miss or "none"))
    print("  arm a: %.0f core-h (%.1f h at 24 thr)  %.2f s per EE game" % (pa / 3600, pa / 3600 / 24, pa / games))
    print("  arm b: %.0f core-h (%.1f h at 24 thr)  %.2f s per EE game" % (pb / 3600, pb / 3600 / 24, pb / games))
    for r in sorted(rows, reverse=True)[:15]:
        print("  %-16s left=%6d s/game a=%7.2f b=%7.2f  core-h a=%6.1f b=%6.1f" % (r[1], r[2], r[3], r[4],
              r[2] * r[3] / 3600, r[2] * r[4] / 3600))
