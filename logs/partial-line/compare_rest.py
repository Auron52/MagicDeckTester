#!/usr/bin/env python3
"""Compare measure_rest.py arms per pinned turn: P (the engine pays each segment knowing only it) vs PR (the same,
plus the stated rest taken from the reference's own later steps of that turn).

Usage: compare_rest.py <measure_rest.jsonl> [--json out.json]
Prints the P -> PR verdict transitions, every strand P has and whether PR fixes it, and every turn P paid exactly as H
(verdict same, no tap difference) that PR changes in any way (the "identically paid turns must not get worse" check).
"""
import collections, json, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analyze as A  # noqa: E402

RANK = {"better": 0, "same": 1, "cost": 2, "resource": 3, "strand": 4}


def main():
    path = sys.argv[1]
    refs, tasks = {}, collections.defaultdict(list)
    for line in open(path):
        d = json.loads(line)
        if d["task"] == "h":
            refs[d["path"]] = d
        else:
            tasks[d["path"]].append(d)
    trans = collections.Counter()
    rows = []
    for pth, r in refs.items():
        if "skip" in r:
            continue
        for x in tasks.get(pth, []):
            if tuple(x["mode"]) != tuple(r["mode"]):
                continue
            t = str(x["task"])
            jp = A.judge(r, t, x["p"], "p")
            jr = A.judge(r, t, x["pr"], "pr")
            stated = any(x.get("rest", {}).values())
            trans[(jp["verdict"], jr["verdict"], stated)] += 1
            rows.append({"path": pth, "turn": int(t), "p": jp, "pr": jr, "stated": stated, "rest": x.get("rest", {})})
    print("P -> PR verdict transitions (stated = the turn had a non-empty stated rest):")
    for (a, b, s), n in sorted(trans.items(), key=lambda kv: (-kv[1])):
        print(f"  {a:9s} -> {b:9s} stated={int(s)}  {n}")
    print("\nP strands:")
    for row in rows:
        if row["p"]["verdict"] == "strand":
            print(f"  {row['path']} T{row['turn']}: PR {row['pr']['verdict']} ({row['pr'].get('sub')}) | P: "
                  f"{row['p'].get('why', '')[:160]} | PR: {row['pr'].get('why', '')[:160]} | rest {row['rest']}")
    print("\nTurns that changed for the worse (PR ranked below P):")
    worse = [row for row in rows if RANK[row["pr"]["verdict"]] > RANK[row["p"]["verdict"]]]
    for row in worse:
        print(f"  {row['path']} T{row['turn']}: {row['p']['verdict']} -> {row['pr']['verdict']} "
              f"({row['pr'].get('sub')}) {row['pr'].get('why', '')[:200]} | rest {row['rest']}")
    print(f"  ({len(worse)})")
    print("\nIdentically paid in P (same, no tap difference) that PR changes at all:")
    ident = [row for row in rows if row["p"]["verdict"] == "same" and not row["p"]["paid_diff"]]
    moved = [row for row in ident if row["pr"]["verdict"] != "same" or row["pr"]["paid_diff"]]
    for row in moved:
        print(f"  {row['path']} T{row['turn']}: PR {row['pr']['verdict']} paid_diff={row['pr']['paid_diff']} "
              f"{row['pr'].get('first_tap')} | rest {row['rest']}")
    print(f"  ({len(moved)} of {len(ident)} identically paid turns; "
          f"{sum(1 for r in ident if r['stated'])} of them had a stated rest)")
    better_paid = [row for row in rows if row["p"]["paid_diff"] and not row["pr"]["paid_diff"]]
    print(f"\nTurns P paid differently from H that PR pays as H: {len(better_paid)}; "
          f"the reverse: {sum(1 for row in rows if not row['p']['paid_diff'] and row['pr']['paid_diff'])}")
    if "--json" in sys.argv:
        json.dump(rows, open(sys.argv[sys.argv.index("--json") + 1], "w"), indent=1)


if __name__ == "__main__":
    main()
