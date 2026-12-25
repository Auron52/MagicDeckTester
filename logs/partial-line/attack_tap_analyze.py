#!/usr/bin/env python3
"""Attack-tap measurement analysis (logs/partial-line/attack-tap-report.md).
Reads the batch stderr's `[atk-tap-game] job=<deck>_<arm> gi=N wt=W pays=.. ...` lines (MTG_ATTACK_TAP_DIAG=1) and
prints, per deck: the base arm's per-game frequency of pre-combat attacker taps, how many were substitutable, how many
cost an attack at combat (still tapped, power > tap gain), and the paired probe-vs-base win-turn delta.
A game with no win (wt <= 0) is scored NOWIN_TURN.
usage: attack_tap_analyze.py <batch.err> [--md]"""
import collections, math, re, sys

NOWIN_TURN = 11
KEYS = ("pays taps subst prepay_taps lost lost_subst lost_dmg turns_lost unattrib swaps").split()
LINE = re.compile(r"\[atk-tap-game\] job=(\S+) gi=(-?\d+) wt=(-?\d+)(.*)$")


def parse(path):
    games = {}   # (deck, arm) -> {gi: (wt, counts)}
    for ln in open(path, errors="replace"):
        m = LINE.search(ln)
        if not m:
            continue
        job, gi, wt, rest = m.group(1), int(m.group(2)), int(m.group(3)), m.group(4)
        deck, _, arm = job.rpartition("_")
        c = dict.fromkeys(KEYS, 0)
        for k, v in re.findall(r"(\w+)=(-?\d+)", rest):
            if k in c:
                c[k] = int(v)
        games.setdefault((deck, arm), {})[gi] = (wt, c)
    return games


def score(wt):
    return wt if wt > 0 else NOWIN_TURN


def main():
    path = sys.argv[1]
    md = "--md" in sys.argv
    g = parse(path)
    decks = sorted({d for d, _ in g})
    rows = []
    tot = collections.Counter()
    for d in decks:
        base = g.get((d, "base"), {})
        probe = g.get((d, "probe"), {})
        n = len(base)
        if n == 0:
            continue
        s = collections.Counter()
        games_with_tap = games_with_lost = 0
        for gi, (wt, c) in base.items():
            for k in KEYS:
                s[k] += c[k]
            games_with_tap += c["taps"] > 0
            games_with_lost += c["lost_subst"] > 0
        pair = [gi for gi in base if gi in probe and base[gi][0] > -10**6 and probe[gi][0] > -10**6]
        diffs = [score(probe[gi][0]) - score(base[gi][0]) for gi in pair]
        faster = sum(1 for x in diffs if x < 0)
        slower = sum(1 for x in diffs if x > 0)
        mean = sum(diffs) / len(diffs) if diffs else 0.0
        var = sum((x - mean) ** 2 for x in diffs) / (len(diffs) - 1) if len(diffs) > 1 else 0.0
        se = math.sqrt(var / len(diffs)) if diffs else 0.0
        bmean = sum(score(base[gi][0]) for gi in pair) / len(pair) if pair else 0.0
        # Among games whose base arm lost an attack to a substitutable tap: how many did the probe move?
        lg = [gi for gi in pair if base[gi][1]["lost_subst"] > 0]
        lg_f = sum(1 for gi in lg if score(probe[gi][0]) < score(base[gi][0]))
        lg_s = sum(1 for gi in lg if score(probe[gi][0]) > score(base[gi][0]))
        swaps = sum(c["swaps"] for wt, c in probe.values())
        nowin = sum(1 for wt, c in base.values() if wt <= 0)
        rows.append((d, n, s, games_with_tap, games_with_lost, len(pair), bmean, mean, se, faster, slower, len(lg),
                     lg_f, lg_s, swaps, nowin))
        tot["n"] += n
        tot["pair"] += len(pair)
        tot["faster"] += faster
        tot["slower"] += slower
        tot["sumdiff"] += sum(diffs)
        for k in KEYS:
            tot[k] += s[k]
        tot["games_with_lost"] += games_with_lost
        tot["lg"] += len(lg)
        tot["lg_f"] += lg_f
        tot["lg_s"] += lg_s
    hdr = ("deck", "games", "taps/g", "subst%", "lost/g", "lost_subst/g", "dmg/lost", "games w/ lost_subst",
           "turns_lost", "unattrib", "base avg", "probe-base", "se", "faster", "slower", "lost-games f/s", "swaps")
    if md:
        print("| " + " | ".join(hdr) + " |")
        print("|" + "---|" * len(hdr))
    else:
        print("\t".join(hdr))
    for (d, n, s, gwt, gwl, npair, bmean, mean, se, f, sl, nlg, lgf, lgs, swaps, nowin) in rows:
        cells = [d, str(n), "%.2f" % (s["taps"] / n), "%.0f%%" % (100.0 * s["subst"] / s["taps"]) if s["taps"] else "-",
                 "%.3f" % (s["lost"] / n), "%.3f" % (s["lost_subst"] / n),
                 "%.2f" % (s["lost_dmg"] / s["lost_subst"]) if s["lost_subst"] else "-",
                 "%d (%.1f%%)" % (gwl, 100.0 * gwl / n), str(s["turns_lost"]), str(s["unattrib"]),
                 "%.3f" % bmean, "%+.4f" % mean, "%.4f" % se, str(f), str(sl), "%d/%d of %d" % (lgf, lgs, nlg),
                 str(swaps)]
        print(("| " + " | ".join(cells) + " |") if md else "\t".join(cells))
    if tot["n"]:
        print()
        print("ALL: games/arm=%d taps=%d subst=%d lost=%d lost_subst=%d games_with_lost_subst=%d paired=%d "
              "faster=%d slower=%d net_turns=%+d mean=%+.4f; lost-subst games faster/slower=%d/%d of %d; unattrib=%d"
              % (tot["n"], tot["taps"], tot["subst"], tot["lost"], tot["lost_subst"], tot["games_with_lost"],
                 tot["pair"], tot["faster"], tot["slower"], tot["sumdiff"], tot["sumdiff"] / max(1, tot["pair"]),
                 tot["lg_f"], tot["lg_s"], tot["lg"], tot["unattrib"]))


main()
