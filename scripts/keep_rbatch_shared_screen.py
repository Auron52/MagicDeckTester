#!/usr/bin/env python3
"""Shared-cell sensitivity check for adaptive bottoming batch sizes.

Sample physical H7 hands, but give every repeated subhand cell one rollout stream
and one global count per batch arm. This still fixes the saved keep/mull decisions
and omits unsampled hands, so it is a cross-check rather than a generator replay.
"""

import argparse
import math
import random
import statistics
from pathlib import Path

from keep_rbatch_screen import BATCHES, CAP, EPS, SE_PRIOR, load_deck, subcomps


def run_arm(choices, streams, truth, global_var, batch):
    n = [2] * len(streams)
    prefixes = []
    for seq in streams:
        s = q = 0.0
        sums, squares = [0.0], [0.0]
        for value in seq:
            s += value
            q += value * value
            sums.append(s)
            squares.append(q)
        prefixes.append((sums, squares))

    def stats(c):
        count = n[c]
        sums, squares = prefixes[c]
        mean = sums[count] / count
        var = max(0.0, squares[count] / count - mean * mean)
        shrunk = (count * var + SE_PRIOR * global_var[c]) / (count + SE_PRIOR)
        return mean, math.sqrt(shrunk / count)

    waves = 0
    while True:
        marked = set()
        for cand, _ in choices:
            vals = [(c, *stats(c)) for c in cand]
            best = min(vals, key=lambda v: (v[1], v[0]))
            if n[best[0]] < CAP:
                marked.add(best[0])
            for c, mean, se in vals:
                if c == best[0] or n[c] >= CAP:
                    continue
                sd = math.hypot(se, best[2])
                diff = mean - best[1]
                prob = 0.5 * math.erfc(diff / (sd * math.sqrt(2))) if sd else (0.5 if diff == 0 else 0)
                if prob > EPS:
                    marked.add(c)
        if not marked:
            break
        for c in marked:
            n[c] = min(CAP, n[c] + batch)
        waves += 1
        if waves > CAP * len(streams):
            raise RuntimeError("shared-cell refinement failed to converge")

    regret = 0.0
    chosen = []
    for cand, weight in choices:
        eligible = [c for c in cand if n[c] > 2]
        if not eligible:
            eligible = cand
        pick = min(eligible, key=lambda c: (stats(c)[0], c))
        chosen.append(pick)
        regret += weight * (truth[pick] - min(truth[c] for c in cand))
    return sum(n), waves, regret, chosen


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--decks", nargs="+", default=["Galadriel", "Burn", "Slivers", "Dragonstorm"])
    ap.add_argument("--hands", type=int, default=100)
    ap.add_argument("--replicates", type=int, default=6)
    ap.add_argument("--seed", type=int, default=20261205)
    args = ap.parse_args()
    rng = random.Random(args.seed)
    for deck in args.decks:
        h7, weights, sizes, avg_var, reference, reach = load_deck(Path(__file__).resolve().parents[1], deck)
        picked = rng.choices(h7, weights=weights, k=args.hands)
        cells = {}
        truth = []
        sigmas = []
        gvars = []
        choices = []
        for hand in picked:
            comp = tuple(hand["comp"])
            for m in range(1, reference["max_mull"] + 1):
                h = 7 - m
                if h not in sizes:
                    continue
                comps = subcomps(comp, h)
                for pd in (0, 1):
                    if not hand["keep"][2 * m + pd]:
                        continue
                    cand = []
                    for sub in comps:
                        key = (h, sub, pd)
                        if key not in cells:
                            mu, var, count = sizes[h][sub][pd]
                            cells[key] = len(truth)
                            truth.append(mu)
                            sigmas.append(math.sqrt((count * var + SE_PRIOR * avg_var[h][pd]) / (count + SE_PRIOR)))
                            gvars.append(avg_var[h][pd])
                        cand.append(cells[key])
                    choices.append((cand, reach[pd][m] / (2 * args.hands)))
        arm = {b: {"work": [], "regret": [], "diff": []} for b in BATCHES}
        for _ in range(args.replicates):
            streams = [[rng.gauss(mu, sd) for _ in range(CAP)] for mu, sd in zip(truth, sigmas)]
            results = {b: run_arm(choices, streams, truth, gvars, b) for b in BATCHES}
            for b, (work, waves, regret, chosen) in results.items():
                arm[b]["work"].append(work)
                arm[b]["regret"].append(regret)
                arm[b]["diff"].append(sum(a != z for a, z in zip(chosen, results[16][3])) / len(choices))
        print(f"{deck}: sampled_H7={args.hands} shared_cells={len(cells)} choices={len(choices)} Rref={reference['R']}", flush=True)
        base_work = statistics.mean(arm[16]["work"])
        for b in BATCHES:
            ratios = [x / y for x, y in zip(arm[b]["work"], arm[16]["work"])]
            deltas = [x - y for x, y in zip(arm[b]["regret"], arm[16]["regret"])]
            print(f"  b{b:2d}: work={statistics.mean(ratios):.3f}x (b16 mean {base_work:.0f}), "
                  f"changed={statistics.mean(arm[b]['diff']):.3%}, "
                  f"model_delta={statistics.mean(deltas):+.5f} turns/game", flush=True)


if __name__ == "__main__":
    main()
