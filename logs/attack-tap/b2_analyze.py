#!/usr/bin/env python3
"""B2 A/B analysis (logs/attack-tap/b2-report.md). Reads the batch stderr's `[win] job=<deck>_<arm> gi=N wt=W` lines
(MTG_DUMP_WINS=1) and stdout's per-job summaries (`<job>: played=.. avg=.. digest=.. ms=.. units=.. cpu=..`).
Per deck: paired b2-vs-base win-turn delta with se, faster / slower games, CPU ratio. A game with no win (wt <= 0) is
scored NOWIN_TURN. --slower prints `deck gi base_wt b2_wt` for every slower game.
usage: b2_analyze.py <batch.err> <batch.out> [--md] [--slower]"""
import collections, math, re, sys

NOWIN_TURN = 11
WIN = re.compile(r"\[win\] job=(\S+) gi=(-?\d+) wt=(-?\d+)")
SUM = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")


def score(wt):
    return wt if wt > 0 else NOWIN_TURN


def main():
    err, out = sys.argv[1], sys.argv[2]
    g = collections.defaultdict(dict)
    for ln in open(err, errors="replace"):
        for m in WIN.finditer(ln):
            deck, _, arm = m.group(1).rpartition("_")
            g[(deck, arm)][int(m.group(2))] = int(m.group(3))
    summ = {}
    for ln in open(out, errors="replace"):
        m = SUM.match(ln.strip())
        if m:
            summ[m.group(1)] = dict(played=int(m.group(2)), avg=float(m.group(3)), digest=m.group(4),
                                    ms=int(m.group(5)), units=int(m.group(6)), cpu=int(m.group(7)))
    decks = sorted({d for d, _ in g})
    md = "--md" in sys.argv
    if md:
        print("| deck | games/arm | base turns | b2 - base | se | faster | slower | changed | CPU b2/base | digests equal |")
        print("|---|---|---|---|---|---|---|---|---|---|")
    slower_list = []
    tot = collections.Counter()
    for d in decks:
        base, b2 = g.get((d, "base"), {}), g.get((d, "b2"), {})
        pair = sorted(set(base) & set(b2))
        diffs = [score(b2[i]) - score(base[i]) for i in pair]
        n = len(diffs)
        mean = sum(diffs) / n if n else 0.0
        var = sum((x - mean) ** 2 for x in diffs) / (n - 1) if n > 1 else 0.0
        se = math.sqrt(var / n) if n else 0.0
        faster = sum(1 for x in diffs if x < 0)
        slower = sum(1 for x in diffs if x > 0)
        changed = sum(1 for i in pair if b2[i] != base[i])
        bmean = sum(score(base[i]) for i in pair) / n if n else 0.0
        sb, s2 = summ.get(d + "_base"), summ.get(d + "_b2")
        cpu = (s2["cpu"] / sb["cpu"]) if sb and s2 and sb["cpu"] else float("nan")
        dig = (sb["digest"] == s2["digest"]) if sb and s2 else None
        for i in pair:
            if score(b2[i]) > score(base[i]):
                slower_list.append((d, i, base[i], b2[i]))
        tot["n"] += n; tot["faster"] += faster; tot["slower"] += slower; tot["sum"] += sum(diffs)
        tot["cpu_b"] += sb["cpu"] if sb else 0; tot["cpu_2"] += s2["cpu"] if s2 else 0
        if md:
            print("| %s | %d | %.4f | %+.4f | %.4f | %d | %d | %d | %.3f | %s |"
                  % (d, n, bmean, mean, se, faster, slower, changed, cpu, dig))
        else:
            print("%-12s n=%5d base=%.4f delta=%+.4f se=%.4f faster=%d slower=%d changed=%d cpu=%.3f digest_eq=%s"
                  % (d, n, bmean, mean, se, faster, slower, changed, cpu, dig))
    if tot["n"]:
        line = ("TOTAL n=%d net_turns=%+d faster=%d slower=%d cpu=%.3f"
                % (tot["n"], tot["sum"], tot["faster"], tot["slower"], tot["cpu_2"] / max(tot["cpu_b"], 1)))
        print(("\n" + line) if md else line)
    if "--slower" in sys.argv:
        for d, i, b, n2 in slower_list:
            print("SLOWER %s gi=%d base=%d b2=%d" % (d, i, b, n2))


main()
