#!/usr/bin/env python3
"""Screen adaptive-bottom batch sizes using finished raw profiles.

This is a model, not an exact replay: raw profiles retain first two moments but
not individual rollout outcomes. We draw paired Gaussian rollout streams with
those moments, apply the generator's argmin/contender test to each sampled H7
bottom choice, and compare against the stored reference mean. Each hand is
independent, so shared subhand sampling and the global keep/mull gate are omitted. Report
sample and policy-regret *proxies*, never a production recommendation.
"""

import argparse
import gzip
import itertools
import json
import math
import random
import statistics
import xml.etree.ElementTree as ET
from pathlib import Path

BATCHES = (1, 2, 4, 8, 16, 30)
CAP = 30
EPS = 0.10
SE_PRIOR = 8.0


def load_deck(root, name):
    deck_dir = root / "decks" / name
    stem = deck_dir.name if (deck_dir / f"{deck_dir.name}.keepmodel.exhaustive.raw.json.gz").exists() else deck_dir.parent.name
    with gzip.open(deck_dir / f"{stem}.keepmodel.exhaustive.raw.json.gz", "rt") as f:
        raw = json.load(f)
    profile_path = deck_dir / f"{stem}.keepmodel.exhaustive.profile.json.gz"
    if profile_path.exists():
        profile_file = gzip.open(profile_path, "rt")
    else:
        profile_file = (deck_dir / f"{stem}.keepmodel.exhaustive.profile.json").open()
    with profile_file as f:
        profile = json.load(f)["exhaustive_keep"]
    if raw["buckets"] != profile["buckets"]:
        raise ValueError(f"{name}: raw/profile buckets differ")
    cards = {}
    cod_path = deck_dir / f"{stem}.cod"
    if cod_path.exists():
        tree = ET.parse(cod_path)
        for zone in tree.getroot().findall("zone"):
            if zone.get("name") != "main":
                continue
            for card in zone.findall("card"):
                cards[card.get("name")] = cards.get(card.get("name"), 0) + int(card.get("number"))
    else:
        for line in (deck_dir / f"{stem}.txt").read_text().splitlines():
            parts = line.strip().split(" ", 1)
            if len(parts) == 2 and parts[0].isdigit():
                cards[parts[1]] = cards.get(parts[1], 0) + int(parts[0])
    bucket_counts = [sum(cards.get(card, 0) for card in bucket) for bucket in raw["buckets"]]
    sizes = {}
    avg_var = {}
    ref_counts = []
    for table in raw["sizes"]:
        h = table["H"]
        if h == 7:
            continue
        entries = {}
        variances = [[], []]
        for e in table["entries"]:
            vals = []
            for pd in (0, 1):
                n = e["count"][pd]
                if n < 1:
                    raise ValueError(f"{name}: H{h} cell with no reference rolls")
                ref_counts.append(n)
                mu = e["sum"][pd] / n
                var = max(0.0, e["sumsq"][pd] / n - mu * mu)
                vals.append((mu, var, n))
                variances[pd].append(var)
            entries[tuple(e["comp"])] = vals
        sizes[h] = entries
        avg_var[h] = [statistics.mean(v) for v in variances]
    h7 = profile["entries"]
    weights = [math.prod(math.comb(n, x) for n, x in zip(bucket_counts, e["comp"])) for e in h7]
    reference = {"R": raw["meta"]["R"], "median_n": statistics.median(ref_counts),
                 "pct_n30": sum(n >= 30 for n in ref_counts) / len(ref_counts),
                 "min_n": min(ref_counts)}
    max_mull = min(6, len(h7[0]["keep"]) // 2 - 1, max(7 - h for h in sizes))
    mass = sum(weights)
    reach = {pd: [1.0] for pd in (0, 1)}
    for pd in (0, 1):
        for m in range(max_mull):
            keep_mass = sum(w for w, e in zip(weights, h7) if e["keep"][2 * m + pd])
            reach[pd].append(reach[pd][-1] * (1.0 - keep_mass / mass))
    reference["max_mull"] = max_mull
    return h7, weights, sizes, avg_var, reference, reach


def subcomps(comp, size):
    cards = list(itertools.chain.from_iterable([i] * x for i, x in enumerate(comp)))
    out = set()
    for ix in itertools.combinations(range(7), size):
        c = [0] * len(comp)
        for j in ix:
            c[cards[j]] += 1
        out.add(tuple(c))
    return sorted(out)


def run_choice(streams, truth, global_var, batch):
    n = [2] * len(streams)
    roots = []
    squares = []
    for seq in streams:
        s = q = 0.0
        sr = [0.0]
        sq = [0.0]
        for value in seq:
            s += value
            q += value * value
            sr.append(s)
            sq.append(q)
        roots.append(sr)
        squares.append(sq)
    waves = 0
    while True:
        means = [roots[i][v] / v for i, v in enumerate(n)]
        best = min(range(len(n)), key=lambda i: (means[i], i))
        se = []
        for i, v in enumerate(n):
            var = max(0.0, squares[i][v] / v - means[i] * means[i])
            shrunk = (v * var + SE_PRIOR * global_var) / (v + SE_PRIOR)
            se.append(math.sqrt(shrunk / v))
        marks = [best]
        for i in range(len(n)):
            if i == best:
                continue
            sd = math.hypot(se[i], se[best])
            diff = means[i] - means[best]
            prob = 0.5 * math.erfc(diff / (sd * math.sqrt(2))) if sd else (0.5 if diff == 0 else 0.0)
            if prob > EPS:
                marks.append(i)
        marks = [i for i in marks if n[i] < CAP]
        if not marks:
            break
        for i in marks:
            n[i] = min(CAP, n[i] + batch)
        waves += 1
        if waves > CAP * len(streams):
            raise RuntimeError("refinement failed to converge")
    means = [roots[i][v] / v for i, v in enumerate(n)]
    # The shipped adaptive bottom policy filters out floor-only cells when any
    # candidate for this hand received a refinement wave.
    refined = [i for i, v in enumerate(n) if v > 2]
    eligible = refined if refined else range(len(n))
    chosen = min(eligible, key=lambda i: (means[i], i))
    return sum(n), waves, truth[chosen] - min(truth), chosen


def summarize(values):
    return statistics.mean(values), statistics.stdev(values) / math.sqrt(len(values)) if len(values) > 1 else 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    ap.add_argument("--decks", nargs="+", default=["Galadriel", "Critter Lifegain", "Giants", "Fluctuator"])
    ap.add_argument("--all-decks", action="store_true", help="include every stored raw-profile directory, including historical lists")
    ap.add_argument("--jsonl", type=Path, help="write machine-readable deck/stratum summaries")
    ap.add_argument("--hands", type=int, default=80, help="hands per uniform/physical stratum")
    ap.add_argument("--replicates", type=int, default=4)
    ap.add_argument("--noise-scale", type=float, default=1.0,
                    help="multiply synthetic per-rollout standard deviations for sensitivity checks")
    ap.add_argument("--strata", choices=("both", "uniform", "physical"), default="both",
                    help="sample both hand distributions or one for a larger focused run")
    ap.add_argument("--seed", type=int, default=20261201)
    args = ap.parse_args()
    if not math.isfinite(args.noise_scale) or args.noise_scale <= 0:
        ap.error("--noise-scale must be finite and positive")
    if args.all_decks:
        args.decks = sorted(str(p.parent.relative_to(args.root / "decks")) for p in
                            (args.root / "decks").rglob("*.keepmodel.exhaustive.raw.json.gz"))
    print("MODEL: paired Gaussian streams from stored raw means/variances; independent bottom choices; no global shared-cell or keep-gate simulation")
    print(f"batches={BATCHES} cap={CAP} hands/stratum={args.hands} replicates={args.replicates} strata={args.strata} noise_scale={args.noise_scale}")
    rng = random.Random(args.seed)
    records = []
    for name in args.decks:
        try:
            h7, weights, sizes, avg_var, reference, reach = load_deck(args.root, name)
        except Exception as exc:
            print(f"\nSKIP {name}: {type(exc).__name__}: {exc}", flush=True)
            records.append({"deck": name, "error": f"{type(exc).__name__}: {exc}"})
            continue
        print(f"\n{name}: H7={len(h7)} reference={reference}", flush=True)
        for stratum in (("uniform", "physical") if args.strata == "both" else (args.strata,)):
            picked = rng.choices(h7, k=args.hands) if stratum == "uniform" else rng.choices(h7, weights=weights, k=args.hands)
            data = {b: {"rolls": [], "waves": [], "regret": [], "wrong": [], "different": []} for b in BATCHES}
            paired = {b: [] for b in BATCHES if b != 16}
            paired_by_hand = {b: [] for b in BATCHES if b != 16}
            paired_game_by_hand = {b: [] for b in BATCHES if b != 16}
            decisions = 0
            cache = {}
            for entry in picked:
                hand_deltas = {b: [] for b in BATCHES if b != 16}
                hand_game_deltas = {b: 0.0 for b in BATCHES if b != 16}
                comp = tuple(entry["comp"])
                for m in range(1, reference["max_mull"] + 1):
                    h = 7 - m
                    if h not in sizes:
                        continue
                    key = (comp, h)
                    if key not in cache:
                        cache[key] = subcomps(comp, h)
                    cand = cache[key]
                    for pd in (0, 1):
                        # Only score a bottom decision used by the full-R profile.
                        # The real generator may also sample uncertain mulligan
                        # decisions, so this remains a cost proxy, not a census.
                        if not entry["keep"][2 * m + pd]:
                            continue
                        truth = [sizes[h][c][pd][0] for c in cand]
                        # Match the engine's variance prior before drawing
                        # synthetic rollout streams, especially for R2 cells.
                        sigma = [args.noise_scale * math.sqrt((cell[2] * cell[1] + SE_PRIOR * avg_var[h][pd])
                                                              / (cell[2] + SE_PRIOR))
                                 for c in cand for cell in [sizes[h][c][pd]]]
                        oracle = min(range(len(cand)), key=lambda i: (truth[i], i))
                        for _ in range(args.replicates):
                            streams = [[rng.gauss(mu, sd) for _ in range(CAP)] for mu, sd in zip(truth, sigma)]
                            arm = {}
                            for batch in BATCHES:
                                rolls, waves, regret, chosen = run_choice(
                                    streams, truth, avg_var[h][pd] * args.noise_scale ** 2, batch)
                                data[batch]["rolls"].append(rolls)
                                data[batch]["waves"].append(waves)
                                data[batch]["regret"].append(regret)
                                data[batch]["wrong"].append(chosen != oracle)
                                arm[batch] = (regret, chosen)
                            for batch in paired:
                                delta = arm[batch][0] - arm[16][0]
                                paired[batch].append(delta)
                                hand_deltas[batch].append(delta)
                                hand_game_deltas[batch] += reach[pd][m] * delta / (2 * args.replicates)
                            for batch in BATCHES:
                                data[batch]["different"].append(arm[batch][1] != arm[16][1])
                            decisions += 1
                for batch in paired_by_hand:
                    if hand_deltas[batch]:
                        paired_by_hand[batch].append(statistics.mean(hand_deltas[batch]))
                    paired_game_by_hand[batch].append(hand_game_deltas[batch])
            print(f"  {stratum}: {decisions} paired bottom-choice simulations")
            result = {"deck": name, "stratum": stratum, "decisions": decisions,
                      "h7": len(h7), "reference": reference, "batches": {}}
            for batch in BATCHES:
                d = data[batch]
                rolls, _ = summarize(d["rolls"])
                waves, _ = summarize(d["waves"])
                regret, se = summarize(d["regret"])
                wrong, _ = summarize(d["wrong"])
                different, _ = summarize(d["different"])
                delta, delta_se = summarize(paired_by_hand[batch]) if batch != 16 else (0.0, 0.0)
                game_delta, game_delta_se = summarize(paired_game_by_hand[batch]) if batch != 16 else (0.0, 0.0)
                result["batches"][batch] = {"rolls": rolls, "waves": waves, "regret": regret,
                    "regret_se": se, "different_vs16": different, "delta_regret_vs16": delta,
                    "delta_regret_se": delta_se, "game_delta_vs16": game_delta,
                    "game_delta_se": game_delta_se}
                print(f"    batch={batch:2d} rolls/choice={rolls:7.2f} waves={waves:5.2f}"
                      f" wrong={wrong:6.3f} diff_pick_vs16={different:6.3f} regret={regret:.5f}±{1.96*se:.5f}"
                      f" Δregret_vs16={delta:+.5f}±{1.96*delta_se:.5f}"
                      f" Δgame={game_delta:+.5f}±{1.96*game_delta_se:.5f}", flush=True)
            records.append(result)
            if args.jsonl:
                with args.jsonl.open("a") as f:
                    f.write(json.dumps(result) + "\n")
    if args.jsonl:
        errors = [r for r in records if "error" in r]
        with args.jsonl.open("a") as f:
            for error in errors:
                f.write(json.dumps(error) + "\n")


if __name__ == "__main__":
    main()
