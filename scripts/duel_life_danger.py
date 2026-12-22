#!/usr/bin/env python3
"""Life-danger curves for the 1v1 small set (docs/design/duel-colour-need-life-danger.md section 3).

USER 2026-12-22 (Q2): "We could even have a number that we set for how dangerous taking damage is vs a particular deck
that we generate from playing goldfish and/or 1v1 games at different life totals. Essentially the question is how much
it speeds them up or makes it impractical to stabilize if you take damage."

ONE pooled batch per curve set (never a loop of batches):
  * GOLDFISH slice: every small-set deck that goldfishes (Enchanted Evening is goldfish-disabled: duel slice only)
    against a target at life L in {20, 18, ..., 2} (job field "target_life"), the same seeds at every L (paired).
    It measures how much each point of our life SPEEDS THEM UP (mean kill turn T_X(L)).
  * DUEL slice: every pairing of the small set, both seats, `--deals` deals each (the census shape: K8 both sides, NC
    on, 100 ms turn budgets, max_turns 15, same_seed_inflight 0), at L = 20 (base) and with ONE side at L in {14, 8, 4}
    (duel "a_start_life" / "b_start_life"), the same deal at every L (paired). The reduced side is "us"; its win rate
    W_X(L) against opponent X measures the whole effect, including "impractical to stabilize".

Fit, per opponent X: W_X isotonic (non-decreasing in L); the drop of each duel segment [L_lo, L_hi] is spread over its
2-point steps in proportion to the goldfish speed-up dT_X (uniform where X has no goldfish slice); below 4 the
[4, 8] segment's density, shaped by the goldfish ratio (capped 3x). An opponent with no duel data falls back to the
goldfish curve x KAPPA (win probability per turn of speed-up; an agent default, the USER's call).

usage:
  duel_life_danger.py manifest <out.json> [--deals N] [--gf-games G] [--probe]
  duel_life_danger.py fit <run_dir> [--curves-dir DIR] [--summary FILE]
  duel_life_danger.py abmanifest <out.json> [--deals N] [--with-five] [--curves-dir DIR]   (the final A/B, for DPE)
      <run_dir> holds batch.err ([duel] lines) and logs/<job>.wins (goldfish).
Curves are written to --curves-dir (default logs/duel/life-danger/curves) as <Deck>.lifedanger.json; they are NOT
copied beside the decks' profiles (decks/) -- that is the parent's / USER's call.
"""
import argparse
import itertools
import json
import math
import re
import statistics
import sys
from pathlib import Path

R = Path(__file__).resolve().parent.parent
DECKS = [
    # tag, deck, profile, census decision budget (None = the deck's profile), goldfish allowed
    ("EE", "decks/Enchanted Evening/Enchanted Evening.cod", "decks/Enchanted Evening/Enchanted Evening.profile.json", 20, False),
    ("Stompy", "decks/Stompy Surprise/Stompy Surprise.cod", "decks/Stompy Surprise/Stompy Surprise.profile.json", 20, True),
    ("Merfolk", "decks/Merfolk/Merfolk.cod", "decks/Merfolk/Merfolk.profile.json", 20, True),
    ("Cyclone", "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod",
     "decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json", 20, True),
    ("MBurn", "decks/Midrange Burn/Midrange Burn.cod", "decks/Midrange Burn/Midrange Burn.profile.json", None, True),
]
NAME = {t: Path(d).stem for t, d, *_ in DECKS}
GF_LIFE = list(range(20, 0, -2))      # 20, 18, ..., 2
DUEL_LIFE = [14, 8, 4]                # the reduced side's life (20 = the base job)
GF_MAX_TURNS = 15
KAPPA = 0.10                          # goldfish-only fallback: win probability per turn of speed-up (USER's call)
# Fresh seeds (no duel manifest under build/scratch/duel or logs/duel uses 96..97e5; the census uses 95.0/95.1e5).
DUEL_SEED_A, DUEL_SEED_B, DUEL_GI = 9620001, 9630001, 7400
GF_SEED = 9700001


def duel_job(a, b, sa, sb, gi, name, a_life=None, b_life=None):
    A, B = DECKS[a], DECKS[b]
    j = {"deck": A[1], "profile": A[2], "games": 1, "max_turns": 15, "weight": 40000, "same_seed_inflight": 0,
         "name": name, "seed": sa, "game_index": gi,
         "duel": {"deck": B[1], "profile": B[2], "seed": sb, "game_index": gi,
                  "race": "on", "respond": "on", "develop": "on", "develop_alt": "on",
                  "a_turn_budget_ms": 100, "b_turn_budget_ms": 100, "log": True,
                  "nc": "on", "nc_known": "on", "a_nc_k": 8, "b_nc_k": 8}}
    if A[3] is not None:
        j["budget_ms"] = A[3]
    if B[3] is not None:
        j["duel"]["budget_ms"] = B[3]
    if a_life is not None:
        j["duel"]["a_start_life"] = a_life
    if b_life is not None:
        j["duel"]["b_start_life"] = b_life
    return j


def cmd_manifest(args):
    jobs = []
    # Duel slice. Seat-swap paired as the census: deal k of {X, Y} gives X and Y the same library seeds in both seats.
    pairs = list(itertools.combinations(range(len(DECKS)), 2))
    for pi, (x, y) in enumerate(pairs):
        for k in range(args.deals):
            deal = pi * 100 + k
            sx, sy, gi = DUEL_SEED_A + deal, DUEL_SEED_B + deal, DUEL_GI + deal
            for a, b, sa, sb in ((x, y, sx, sy), (y, x, sy, sx)):
                tag = f"LDD__{DECKS[a][0]}__{DECKS[b][0]}__{k:02d}"
                lives = [None] + (DUEL_LIFE if not args.probe else [8])
                for L in lives:
                    if L is None:
                        jobs.append(duel_job(a, b, sa, sb, gi, f"{tag}__base"))
                    else:
                        jobs.append(duel_job(a, b, sa, sb, gi, f"{tag}__a{L:02d}", a_life=L))
                        if not args.probe:
                            jobs.append(duel_job(a, b, sa, sb, gi, f"{tag}__b{L:02d}", b_life=L))
    # Goldfish slice (cheap; pooled into the same batch).
    for t, deck, prof, _bud, gf in DECKS:
        if not gf or args.gf_games <= 0:
            continue
        for L in GF_LIFE:
            jobs.append({"deck": deck, "profile": prof, "games": args.gf_games, "seed": GF_SEED, "max_turns": GF_MAX_TURNS,
                         "target_life": L, "name": f"LDG__{t}__L{L:02d}"})
    if args.probe:
        # A short probe: deal 0 of every pairing, one seat, base + one side at 8, and a small goldfish slice.
        keep = set()
        for pi, (x, y) in enumerate(pairs):
            a, b = (x, y) if pi % 2 == 0 else (y, x)
            keep |= {f"LDD__{DECKS[a][0]}__{DECKS[b][0]}__00__base", f"LDD__{DECKS[a][0]}__{DECKS[b][0]}__00__a08"}
        jobs = [j for j in jobs if j["name"] in keep or j["name"].startswith("LDG__")]
    Path(args.out).write_text(json.dumps({"jobs": jobs}, indent=1) + "\n")
    nd = sum(1 for j in jobs if "duel" in j)
    ng = sum(j["games"] for j in jobs if "duel" not in j)
    print(f"{args.out}: {len(jobs)} jobs ({nd} duels, {ng} goldfish games)")


AB_ARMS = {
    # arm: levers set on BOTH sides (job "flags" = side A, duel "b_flags" = side B)
    "DEF": {},
    "FD": {"MTG_DUEL_FETCH_DEFER": True},
    "NEED": {"MTG_DUEL_COLOUR_NEED": True},
    "NEEDL": {"MTG_DUEL_COLOUR_NEED": True, "MTG_DUEL_LIFE_LEAF": True},
}
AB_SEED_A, AB_SEED_B, AB_GI = 9640001, 9650001, 7800
FIVE = ("Five", "decks/Five Colour/Five Colour.cod", "decks/Five Colour/Five Colour.profile.json", 20, True)


def cmd_abmanifest(args):
    """The final A/B (run by the DPE route, not here): small set, all pairings, both seats, same deals in every arm,
    arms interleaved per deal so a partial run stays paired. Curves: a_danger / b_danger name the generated curve of
    the OPPONENT when it exists in --curves-dir (else the built-in default by pressures_life)."""
    decks = list(DECKS) + ([FIVE] if args.with_five else [])
    curves = Path(args.curves_dir)
    def curve(t):
        f = curves / f"{Path(dict((d[0], d[1]) for d in decks)[t]).stem}.lifedanger.json"
        return str(f) if f.exists() else None
    jobs = []
    pairs = list(itertools.combinations(range(len(decks)), 2))
    for k in range(args.deals):
        for pi, (x, y) in enumerate(pairs):
            deal = pi * 1000 + k
            sx, sy, gi = AB_SEED_A + deal, AB_SEED_B + deal, AB_GI + deal
            for a, b, sa, sb in ((x, y, sx, sy), (y, x, sy, sx)):
                for arm, flags in AB_ARMS.items():
                    A, B = decks[a], decks[b]
                    j = {"deck": A[1], "profile": A[2], "games": 1, "max_turns": 15, "weight": 40000,
                         "same_seed_inflight": 0, "name": f"LAB_{arm}__{A[0]}__{B[0]}__{k:02d}", "seed": sa,
                         "game_index": gi,
                         "duel": {"deck": B[1], "profile": B[2], "seed": sb, "game_index": gi,
                                  "race": "on", "respond": "on", "develop": "on", "develop_alt": "on",
                                  "a_turn_budget_ms": 100, "b_turn_budget_ms": 100, "log": True,
                                  "nc": "on", "nc_known": "on", "a_nc_k": 8, "b_nc_k": 8}}
                    if A[3] is not None:
                        j["budget_ms"] = A[3]
                    if B[3] is not None:
                        j["duel"]["budget_ms"] = B[3]
                    if flags:
                        j["flags"] = dict(flags)
                        j["duel"]["b_flags"] = dict(flags)
                        ca, cb = curve(B[0]), curve(A[0])   # A's curve describes B, and B's describes A
                        if ca:
                            j["duel"]["a_danger"] = ca
                        if cb:
                            j["duel"]["b_danger"] = cb
                    jobs.append(j)
    Path(args.out).write_text(json.dumps({"jobs": jobs}, indent=1) + "\n")
    print(f"{args.out}: {len(jobs)} jobs ({len(pairs)} pairings x 2 seats x {args.deals} deals x {len(AB_ARMS)} arms)")


def isotonic_up(xs, ys, ws):
    """Weighted isotonic regression, non-decreasing in x (pool adjacent violators). xs ascending."""
    blocks = [[y, w, 1] for y, w in zip(ys, ws)]
    i = 0
    while i < len(blocks) - 1:
        if blocks[i][0] > blocks[i + 1][0] + 1e-12:
            y1, w1, n1 = blocks[i]
            y2, w2, n2 = blocks[i + 1]
            w = w1 + w2
            blocks[i] = [(y1 * w1 + y2 * w2) / w if w > 0 else (y1 + y2) / 2, w, n1 + n2]
            del blocks[i + 1]
            i = max(i - 1, 0)
        else:
            i += 1
    out = []
    for y, _w, n in blocks:
        out += [y] * n
    return out


def read_duels(run):
    rows = {}
    err = run / "batch.err"
    if not err.exists():
        return rows
    for line in open(err, errors="replace"):
        if not line.startswith("[duel] "):
            continue
        m = dict(re.findall(r"(\w+)=(\S+)", line))
        if m.get("job", "").startswith("LDD__"):
            rows[m["job"]] = m
    return rows


def read_goldfish(run):
    out = {}
    for f in sorted((run / "logs").glob("LDG__*.wins")):
        turns = []
        for line in f.read_text().split("\n"):
            p = line.split()
            if len(p) >= 2:
                t = int(p[1])
                turns.append(t if 0 < t <= GF_MAX_TURNS else GF_MAX_TURNS + 1)
        _, tag, lv = f.stem.split("__")
        out.setdefault(tag, {})[int(lv[1:])] = turns
    return out


def cmd_fit(args):
    run = Path(args.run_dir)
    curves_dir = Path(args.curves_dir)
    curves_dir.mkdir(parents=True, exist_ok=True)
    duels = read_duels(run)
    gf = read_goldfish(run)
    lines = [f"# Life-danger curves ({run})", "",
             f"{len(duels)} duels, goldfish decks: {', '.join(sorted(gf)) or 'none'}", ""]
    # W[opp][L] = list of 0/1 outcomes for the side at life L against opp (L = 20: both sides of every base job).
    W = {t: {} for t, *_ in DECKS}
    cpu = []
    for job, r in duels.items():
        _, a, b, _k, var = job.split("__")
        win = r.get("winner")
        cpu.append((int(r.get("a_cpu_ms", 0)) + int(r.get("b_cpu_ms", 0))) / 1000.0)
        if var == "base":
            W[b].setdefault(20, []).append(1 if win == "A" else 0)
            W[a].setdefault(20, []).append(1 if win == "B" else 0)
        elif var[0] == "a":
            W[b].setdefault(int(var[1:]), []).append(1 if win == "A" else 0)
        elif var[0] == "b":
            W[a].setdefault(int(var[1:]), []).append(1 if win == "B" else 0)
    if cpu:
        lines += [f"Duel CPU: {sum(cpu) / 3600:.1f} core-h, mean {statistics.mean(cpu):.0f} s/duel, "
                  f"max {max(cpu):.0f} s", ""]
    lines += ["## Goldfish: mean kill turn vs target life (no kill = 16)", "",
              "| deck | " + " | ".join(str(L) for L in GF_LIFE) + " |", "|---|" + "---|" * len(GF_LIFE)]
    T = {}
    for t in gf:
        Ls = sorted(gf[t])
        means = [statistics.mean(gf[t][L]) for L in Ls]
        T[t] = dict(zip(Ls, isotonic_up(Ls, means, [len(gf[t][L]) for L in Ls])))
        lines.append(f"| {t} | " + " | ".join(f"{statistics.mean(gf[t][L]):.2f}" if L in gf[t] else "-" for L in GF_LIFE) + " |")
    lines += ["", "## Duel: the reduced side's win rate against each opponent", "",
              "| opponent | " + " | ".join(f"L={L} (n)" for L in [20] + DUEL_LIFE) + " |", "|---|" + "---|" * 4]
    for opp in W:
        lines.append(f"| {opp} | " + " | ".join(
            f"{statistics.mean(W[opp][L]):.2f} ({len(W[opp][L])})" if W[opp].get(L) else "-" for L in [20] + DUEL_LIFE) + " |")
    lines += ["", "## Curves (per-point danger, win probability per life point)", ""]
    grid = list(range(2, 21, 2))
    for opp, deck, *_ in DECKS:
        g = None
        if opp in T:
            # speed-up density at the 2-point steps: turns saved per point between L and L+2.
            g = {L: max(0.0, T[opp].get(L + 2, T[opp][L]) - T[opp][L]) / 2.0 + 1e-3 for L in grid}
        knots = sorted(L for L in W[opp] if W[opp][L])
        pp = {}
        source = None
        if len(knots) >= 2:
            ys = isotonic_up(knots, [statistics.mean(W[opp][L]) for L in knots], [len(W[opp][L]) for L in knots])
            Wf = dict(zip(knots, ys))
            for lo, hi in zip(knots, knots[1:]):
                drop = max(0.0, Wf[hi] - Wf[lo])
                steps = [L for L in grid if lo <= L < hi]
                wts = [g[L] if g else 1.0 for L in steps]
                tot = sum(wts) or 1.0
                for L, w in zip(steps, wts):
                    pp[L] = drop * w / tot / 2.0      # per point over a 2-point step
            # below the lowest knot: the lowest segment's density shaped by the goldfish ratio (capped 3x)
            lo_seg = [L for L in grid if knots[0] <= L < knots[1]]
            base = statistics.mean(pp[L] for L in lo_seg) if lo_seg else 0.0
            gbase = statistics.mean(g[L] for L in lo_seg) if (g and lo_seg) else 1.0
            for L in grid:
                if L < knots[0]:
                    pp[L] = base * min(3.0, (g[L] / gbase) if g else 1.0)
                elif L >= knots[-1]:
                    pp.setdefault(L, 0.0)
            source = "duel+goldfish" if g else "duel"
        elif g:
            for L in grid:
                pp[L] = KAPPA * g[L]
            source = "goldfish"
        if source is None:
            lines.append(f"- {opp}: no data")
            continue
        life = sorted(pp)
        cur = {"version": 1, "opponent": NAME[opp], "source": source, "life": life,
               "per_point": [round(pp[L], 6) for L in life],
               "fit": {"duel_win_rate": {str(L): [statistics.mean(W[opp][L]), len(W[opp][L])] for L in W[opp] if W[opp][L]},
                       "goldfish_mean_kill_turn": {str(L): v for L, v in sorted(T.get(opp, {}).items())},
                       "kappa_goldfish_only": KAPPA},
               "meta": {"run": str(run), "generator": "scripts/duel_life_danger.py"}}
        out = curves_dir / f"{NAME[opp]}.lifedanger.json"
        out.write_text(json.dumps(cur, indent=1) + "\n")
        cost = lambda a, b: sum(pp.get(L, 0.0) * 2 for L in grid if b <= L < a)
        lines.append(f"- **{NAME[opp]}** ({source}): " + ", ".join(f"{L}:{pp[L]:.4f}" for L in reversed(life))
                     + f"  | cost 20->18 {cost(20, 18):.3f}, 10->8 {cost(10, 8):.3f}, 6->4 {cost(6, 4):.3f} -> {out}")
    text = "\n".join(lines) + "\n"
    if args.summary:
        Path(args.summary).write_text(text)
    print(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("manifest")
    m.add_argument("out")
    m.add_argument("--deals", type=int, default=4)
    m.add_argument("--gf-games", type=int, default=100)
    m.add_argument("--probe", action="store_true")
    m.set_defaults(func=cmd_manifest)
    b = sub.add_parser("abmanifest")
    b.add_argument("out")
    b.add_argument("--deals", type=int, default=10)
    b.add_argument("--with-five", action="store_true", help="add Five Colour vs the small set (its fetch doctrine)")
    b.add_argument("--curves-dir", default=str(R / "logs/duel/life-danger/curves"))
    b.set_defaults(func=cmd_abmanifest)
    f = sub.add_parser("fit")
    f.add_argument("run_dir")
    f.add_argument("--curves-dir", default=str(R / "logs/duel/life-danger/curves"))
    f.add_argument("--summary", default=None)
    f.set_defaults(func=cmd_fit)
    a = ap.parse_args()
    a.func(a)


if __name__ == "__main__":
    main()
