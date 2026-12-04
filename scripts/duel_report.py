#!/usr/bin/env python3
"""Duel S1 experiment REPORT (called by `scripts/duel_compare.py report <outdir>`; see that file's docstring).

Reads <outdir>/pairs.json, <outdir>/batch.err ([duel] lines), <outdir>/batch.out (per-job cpu) and <outdir>/*.wins
(the solo games' per-game win turns and digests), the control-mode cache (ee-v2-d-results.json, baseline40-v4) and
the S0 traces (EE's 200 control games and the gauntlet's baseline games, frozen binary, digest-identical).

(a) COST: CPU per duel (both side threads) per arm against the solo goldfish games the pair is made of.
(b) CONTROL MODE vs THE DUEL, pair for pair: control mode's race_win (chain E, the headline) against the duel's
    win-by-H, per deck and over decks at equal weight; paired se; McNemar discordant counts.
(c) CHEAP SCORE: how well features of EE's SOLO game (+ the cached gauntlet game) predict the duel outcome. Logistic
    models fitted with grouped cross-validation (folds by EE game, so a held-out EE game was never seen in fitting:
    the situation of a mulligan generator scoring a new hand). Held-out log loss, Brier, accuracy, per-deck bias.
"""
import glob
import json
import math
import os
import random
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_score as cs  # noqa: E402
import true1v1_s0 as s0  # noqa: E402

H = 12
DUEL_RE = re.compile(r"^\[duel\] job=(\S+) gi=(\d+) a_seed=(\d+) b_seed=(\d+) a_play=(\d) parity=(\S+) winner=(\S+) "
                     r"round=(\d+) a_life=(-?\d+) b_life=(-?\d+) .*?msgs=(\d+) blocks=(\d+) units=(\d+)"
                     r"(?: a_cpu_ms=(\d+) b_cpu_ms=(\d+))?")
COST_RE = re.compile(r"^\[duel-cost\] job=(\S+) gi=\d+ side=([AB]) setup_cpu_ms=(\d+) fresh=(\d+)/(\d+)/(\d+) "
                     r"live=(\d+)/(\d+)/(\d+) skippable=(\d+)/(\d+)/(\d+) blk=(\d+)/(\d+)/(\d+)(?: hand=(\S*))?")
JOB_RE = re.compile(r"^(\S+): played=(\d+) avg=\S+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")


def mean(xs):
    xs = list(xs)
    return sum(xs) / len(xs) if xs else float("nan")


def sd(xs):
    xs = list(xs)
    if len(xs) < 2:
        return float("nan")
    m = mean(xs)
    return math.sqrt(sum((x - m) ** 2 for x in xs) / (len(xs) - 1))


def pct(x):
    return "%5.1f%%" % (100 * x) if x == x else "   -  "


# ----------------------------------------------------------------------------------------------------------------
# Inputs
# ----------------------------------------------------------------------------------------------------------------

def read_duels(outdir, costs):
    duels = {}
    with open(os.path.join(outdir, "batch.err"), errors="replace") as f:
        for line in f:
            m = DUEL_RE.match(line)
            c = COST_RE.match(line)
            if c:
                v = [int(x) for x in c.groups()[2:15]]
                costs[(c.group(1), c.group(2))] = {
                    "setup_cpu": v[0], "fresh": v[1:4], "live": v[4:7], "skip": v[7:10], "blk": v[10:13],
                    "hand": c.group(16)}
                continue
            if not m:
                continue
            job = m.group(1)
            duels[job] = {"winner": m.group(7), "round": int(m.group(8)), "a_life": int(m.group(9)),
                          "b_life": int(m.group(10)), "msgs": int(m.group(11)), "blocks": int(m.group(12)),
                          "units": int(m.group(13)), "a_play": m.group(5) == "1",
                          "cpu_ms": (int(m.group(14)) + int(m.group(15))) if m.group(14) else None,
                          "a_cpu_ms": int(m.group(14)) if m.group(14) else None,
                          "b_cpu_ms": int(m.group(15)) if m.group(15) else None}
    return duels


def read_jobs(outdir):
    jobs = {}
    with open(os.path.join(outdir, "batch.out"), errors="replace") as f:
        for line in f:
            m = JOB_RE.match(line)
            if m:
                jobs[m.group(1)] = {"played": int(m.group(2)), "digest": m.group(3), "ms": int(m.group(4)),
                                   "units": int(m.group(5)), "cpu_ms": int(m.group(6))}
    return jobs


def read_wins(path):
    out = {}
    if not os.path.exists(path):
        return out
    for line in open(path):
        p = line.split()
        if len(p) >= 3:
            out[int(p[0])] = (int(p[1]), p[2])
    return out


# ----------------------------------------------------------------------------------------------------------------
# Logistic regression (pure python, L2, Newton steps; small feature counts)
# ----------------------------------------------------------------------------------------------------------------

def solve(a, b):
    n = len(b)
    m = [row[:] + [b[i]] for i, row in enumerate(a)]
    for c in range(n):
        p = max(range(c, n), key=lambda r: abs(m[r][c]))
        m[c], m[p] = m[p], m[c]
        if abs(m[c][c]) < 1e-12:
            continue
        for r in range(n):
            if r != c:
                f = m[r][c] / m[c][c]
                if f:
                    for k in range(c, n + 1):
                        m[r][k] -= f * m[c][k]
    return [m[i][n] / m[i][i] if abs(m[i][i]) > 1e-12 else 0.0 for i in range(n)]


def sigmoid(z):
    if z >= 0:
        return 1.0 / (1.0 + math.exp(-z))
    e = math.exp(z)
    return e / (1.0 + e)


def fit_logit(X, y, l2=1.0, iters=30):
    d = len(X[0])
    w = [0.0] * d
    for _ in range(iters):
        g = [0.0] * d
        hm = [[0.0] * d for _ in range(d)]
        for x, t in zip(X, y):
            p = sigmoid(sum(a * b for a, b in zip(w, x)))
            r = p - t
            s = p * (1 - p)
            for i in range(d):
                g[i] += r * x[i]
                xi = x[i] * s
                for j in range(i, d):
                    hm[i][j] += xi * x[j]
        for i in range(1, d):          # no penalty on the intercept (column 0)
            g[i] += l2 * w[i]
            hm[i][i] += l2
        for i in range(d):
            for j in range(i):
                hm[i][j] = hm[j][i]
        step = solve(hm, g)
        w = [a - b for a, b in zip(w, step)]
        if max(abs(s_) for s_ in step) < 1e-7:
            break
    return w


def standardise(rows):
    d = len(rows[0])
    mu = [mean(r[i] for r in rows) for i in range(d)]
    sg = [sd([r[i] for r in rows]) or 1.0 for i in range(d)]
    sg = [s_ if s_ == s_ and s_ > 1e-9 else 1.0 for s_ in sg]
    return mu, sg


def grouped_cv(rows, y, groups, folds=10, seed=7, l2=1.0):
    """-> held-out probabilities, fold by group (EE game)."""
    gs = sorted(set(groups))
    rng = random.Random(seed)
    rng.shuffle(gs)
    fold_of = {g: i % folds for i, g in enumerate(gs)}
    pred = [None] * len(rows)
    for f in range(folds):
        tr = [i for i in range(len(rows)) if fold_of[groups[i]] != f]
        te = [i for i in range(len(rows)) if fold_of[groups[i]] == f]
        if not te:
            continue
        mu, sg = standardise([rows[i] for i in tr])
        X = [[1.0] + [(rows[i][k] - mu[k]) / sg[k] for k in range(len(mu))] for i in tr]
        w = fit_logit(X, [y[i] for i in tr], l2=l2)
        for i in te:
            x = [1.0] + [(rows[i][k] - mu[k]) / sg[k] for k in range(len(mu))]
            pred[i] = sigmoid(sum(a * b for a, b in zip(w, x)))
    return pred


def scores(p, y):
    eps = 1e-6
    ll = -mean(t * math.log(max(eps, q)) + (1 - t) * math.log(max(eps, 1 - q)) for q, t in zip(p, y))
    br = mean((q - t) ** 2 for q, t in zip(p, y))
    acc = mean(1.0 if (q >= 0.5) == (t == 1) else 0.0 for q, t in zip(p, y))
    return ll, br, acc


def auc(p, y):
    pos = [q for q, t in zip(p, y) if t]
    neg = [q for q, t in zip(p, y) if not t]
    if not pos or not neg:
        return float("nan")
    s_ = 0.0
    for a in pos:
        for b in neg:
            s_ += 1.0 if a > b else 0.5 if a == b else 0.0
    return s_ / (len(pos) * len(neg))


# ----------------------------------------------------------------------------------------------------------------
# Features
# ----------------------------------------------------------------------------------------------------------------

def ee_features(g, tr_info):
    """EE's solo game -> features (its control-mode record + its S0 trace)."""
    w = cs.censor_w(g.get("w"), H)
    eff = g.get("effects") or []
    kinds = Counter()
    first = {}
    for e in eff:
        for k in (e.get("kinds") or [e.get("kind")]):
            kinds[k] += 1
            first.setdefault(k, int(e["round"]))
    lock = [int(e["round"]) for e in eff if ":loop" in (e.get("spec") or "") or "lock" in (e.get("kind") or "")]
    f = {"w": w, "won12": 1.0 if w <= H else 0.0, "n_eff": float(len(eff)),
         "first_eff": float(min((int(e["round"]) for e in eff), default=H + 1)),
         "lock_round": float(min(lock) if lock else H + 1), "has_lock": 1.0 if lock else 0.0,
         "play": 1.0 if g.get("on_the_play") else 0.0}
    rounds = (tr_info or {}).get("rounds") or {}
    cum = 0
    for r in range(1, 9):
        rr = rounds.get(r)
        if rr:
            cum += sum(a[1] for a in rr["att"]) + rr["noncombat"]
        if r in (4, 5, 6):
            f["dmg_by%d" % r] = float(cum)
    natt = [len(rounds[r]["att"]) for r in rounds if rounds[r]["att"]]
    f["max_attackers"] = float(max(natt) if natt else 0)
    big = [max((a[1] for a in rounds[r]["att"]), default=0) for r in rounds]
    f["max_attacker_power"] = float(max(big) if big else 0)
    return f


def gauntlet_features(board_by_turn, cards, k):
    f = {"k": float(k if k is not None else 16)}
    for t in (2, 3, 4, 5):
        b = board_by_turn.get(t) or (board_by_turn.get(max(board_by_turn)) if board_by_turn and t > max(board_by_turn) else [])
        n = tough = 0
        for p in b or []:
            c = s0.as_creature(cards, p, 0, False)
            if c is not None and c[3]:
                n += 1
                tough += c[1]
        f["g_creatures_t%d" % t] = float(n)
        f["g_tough_t%d" % t] = float(tough)
    return f


# ----------------------------------------------------------------------------------------------------------------
# The report
# ----------------------------------------------------------------------------------------------------------------

def report(a):
    import duel_compare as dc
    outdir = a.outdir
    meta = json.load(open(os.path.join(outdir, "pairs.json")))
    pairs = meta["pairs"]
    arms = meta["arms"]
    res, base = dc.load(a.control_mode)
    games = {g["game"]: g for g in res["games"]}
    costs = {}
    duels = read_duels(outdir, costs)
    jobs = read_jobs(outdir)
    cards = s0.Cards(a.cards)
    L = []

    # ---- identity of the solo games against the cache
    L.append("# Duel S1 experiment report (%s)" % outdir)
    L.append("")
    L.append("## Solo games vs the control-mode cache")
    ee_w = {}
    for eg in games:
        ee_w.update(read_wins(os.path.join(outdir, "solo__ee__e%03d.wins" % eg)))
    s0w = read_wins(os.path.join(os.path.dirname(a.s0_traces), "enchanted_evening__ctrl.wins"))
    wm = sum(1 for gi, g in games.items() if gi in ee_w and cs.censor_w(g.get("w"), 15) == cs.censor_w(ee_w[gi][0] if ee_w[gi][0] > 0 else None, 15))
    dm = sum(1 for gi in ee_w if gi in s0w and ee_w[gi][1] == s0w[gi][1])
    L.append("* EE solo: %d / %d games, W equal to the cache's %d, digest equal to the S0 trace run's %d"
             % (len(ee_w), len(games), wm, dm))
    for d in meta["decks"]:
        gw = {}
        for gi in range(20):
            gw.update(read_wins(os.path.join(outdir, "solo__%s__g%02d.wins" % (d, gi))))
        bd = {r["gi"]: r for r in base[d]["games"]}
        same = sum(1 for gi in gw if gi in bd and gw[gi][1] == bd[gi]["digest"])
        L.append("* %-16s solo %2d games, digest equal to baseline40-v4: %d" % (d, len(gw), same))

    # ---- per-pair table
    ee_tr, g_tr = {}, {}
    rows = []
    for p in pairs:
        g = games[p["ee_game"]]
        rec = next(r for r in g["gauntlet"][p["deck"]] if r["gi"] == p["g_gi"])
        rounds = [int(e["round"]) for e in g["effects"]]
        play = bool(g["on_the_play"])
        e = s0.pair_e(g.get("w"), rounds, rec, H)
        row = dict(p)
        row["k"] = rec.get("k")
        row["w"] = cs.censor_w(g.get("w"), H)
        row["E"] = e
        row["cm_win"] = 1 if cs.race_win(e, rec.get("k"), play, H) else 0
        row["none_win"] = 1 if cs.race_win(row["w"], rec.get("k"), play, H) else 0
        # S0 open-loop block replay (LOWER, UPPER) from the traces
        if p["ee_game"] not in ee_tr:
            tp = os.path.join(a.s0_traces, "%s_gi%d.json" % (s0.EE_JOB, p["ee_game"]))
            if os.path.exists(tp):
                t = json.load(open(tp))
                info = s0.ee_rounds(t, cards)
                info["statics"] = s0.ee_statics(t)
                ee_tr[p["ee_game"]] = info
            else:
                ee_tr[p["ee_game"]] = None
        key = (p["deck"], p["g_gi"])
        if key not in g_tr:
            tp = os.path.join(a.s0_traces, "%s__base_gi%d.json" % (p["deck"], p["g_gi"]))
            g_tr[key] = s0.gauntlet_boards(json.load(open(tp))) if os.path.exists(tp) else None
        for pol in ("lower", "upper"):
            if ee_tr[p["ee_game"]] is None or g_tr[key] is None:
                row["s0_" + pol] = None
                continue
            w2 = s0.simulate(ee_tr[p["ee_game"]], g_tr[key], play, g["effects"], cards, pol)
            w2c = cs.censor_w(w2, H)
            if g.get("w") is not None and w2 is not None and w2 < g["w"]:
                w2c = cs.censor_w(g["w"], H)
            e2 = s0.pair_e(w2c, rounds, rec, H)
            row["s0_" + pol] = 1 if cs.race_win(e2, rec.get("k"), play, H) else 0
            row["s0_%s_E" % pol] = e2
        for arm in arms:
            j = "%s__%s__e%03d_g%02d" % (arm, p["deck"], p["ee_game"], p["g_gi"])
            dr = duels.get(j)
            if dr is None:
                continue
            row[arm] = 1 if dr["winner"] == "A" and dr["round"] <= H else 0
            row[arm + "_15"] = 1 if dr["winner"] == "A" else 0
            row[arm + "_d"] = dr
        row["fe"] = ee_features(g, ee_tr[p["ee_game"]])
        row["fg"] = gauntlet_features(g_tr[key] or {}, cards, rec.get("k"))
        rows.append(row)

    # ---- pairing: each side's kept hand in the duel equals its solo (cached) game's opening hand
    def trace_hand(path):
        if not os.path.exists(path):
            return None
        t = json.load(open(path))
        return ",".join(str(c["card"]) for c in (t.get("openingHand") or []))
    th = {}
    same = Counter()
    for j in duels:
        m = re.match(r"^(\w+?)__(\w+?)__e(\d+)_g(\d+)$", j)
        if not m:
            continue
        for side, key, path in (("A", ("ee", int(m.group(3))),
                                 os.path.join(a.s0_traces, "%s_gi%d.json" % (s0.EE_JOB, int(m.group(3))))),
                                ("B", (m.group(2), int(m.group(4))),
                                 os.path.join(a.s0_traces, "%s__base_gi%d.json" % (m.group(2), int(m.group(4)))))):
            if key not in th:
                th[key] = trace_hand(path)
            h = (costs.get((j, side)) or {}).get("hand")
            if h is None or th[key] is None:
                same[side + " unknown"] += 1
            else:
                same[side + (" same" if h == th[key] else " DIFFERS")] += 1
    L.append("* kept hand in the duel vs the solo game's opening hand (S0 trace): %s" % dict(sorted(same.items())))

    # ---- (a) cost
    L.append("")
    L.append("## (a) Cost: CPU per duel vs the solo goldfish games")
    ee_g = {eg: jobs["solo__ee__e%03d" % eg]["cpu_ms"] for eg in games if "solo__ee__e%03d" % eg in jobs}
    gg = {(d, gi): jobs["solo__%s__g%02d" % (d, gi)]["cpu_ms"] for d in meta["decks"] for gi in range(20)
          if "solo__%s__g%02d" % (d, gi) in jobs}
    ee_ms = mean(ee_g.values())
    g_ms = {d: mean(v for (dd, _), v in gg.items() if dd == d) for d in meta["decks"]}
    L.append("* EE solo goldfish (its control game, d5 b20): %.1f s CPU per game" % (ee_ms / 1000))
    L.append("")
    L.append("| arm | duels | CPU s / duel (mean) | median | p90 | max | EE side | gauntlet side | x (EE solo + gauntlet solo) |")
    L.append("|---|---|---|---|---|---|---|---|---|")
    for arm in arms:
        ds = [r[arm + "_d"] for r in rows if arm + "_d" in r and r[arm + "_d"]["cpu_ms"] is not None]
        if not ds:
            continue
        c = sorted(x["cpu_ms"] / 1000 for x in ds)
        ea = mean(x["a_cpu_ms"] / 1000 for x in ds)
        gb = mean(x["b_cpu_ms"] / 1000 for x in ds)
        solo = mean((ee_g.get(r["ee_game"], ee_ms) + gg.get((r["deck"], r["g_gi"]), 0)) / 1000
                    for r in rows if arm + "_d" in r)
        L.append("| %s | %d | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f | %.2f |"
                 % (arm, len(c), mean(c), c[len(c) // 2], c[int(0.9 * (len(c) - 1))], c[-1], ea, gb, mean(c) / solo))
    L.append("")
    L.append("Where the duel's CPU goes (per duel, mean; units = search work units). FRESH = a turn with no queued "
             "plan (a goldfish game searches it too); LIVE = a turn whose queued line was dropped because the other "
             "side acted (a goldfish game would have replayed it: the duel's EXTRA re-solve); SKIPPABLE = the LIVE "
             "turns where provably nothing the line assumed changed; blocks = the defender's searched declarations. "
             "S1 has NO mid-turn re-solve: channel messages apply between turns (sorcery speed).")
    L.append("")
    L.append("| arm | side | setup s | fresh n / s / Munits | live n / s / Munits | skippable n / s | blocks calls / cands / s |")
    L.append("|---|---|---|---|---|---|---|")
    for arm in arms:
        for side in ("A", "B"):
            cs_ = [costs[(j, side)] for j in duels if j.startswith(arm + "__") and (j, side) in costs]
            if not cs_:
                continue
            f = lambda k, i: mean(c[k][i] for c in cs_)
            L.append("| %s | %s | %.1f | %.1f / %.1f / %.2f | %.1f / %.1f / %.2f | %.2f / %.1f | %.1f / %.0f / %.2f |"
                     % (arm, "EE" if side == "A" else "gauntlet", mean(c["setup_cpu"] for c in cs_) / 1000,
                        f("fresh", 0), f("fresh", 2) / 1000, f("fresh", 1) / 1e6,
                        f("live", 0), f("live", 2) / 1000, f("live", 1) / 1e6,
                        f("skip", 0), f("skip", 2) / 1000, f("blk", 0), f("blk", 1), f("blk", 2) / 1000))
    L.append("")
    L.append("Per deck, arm B: CPU s per duel / (EE solo + that deck's solo game):")
    L.append("")
    L.append("| deck | gauntlet solo s | B duel s | ratio |")
    L.append("|---|---|---|---|")
    for d in meta["decks"]:
        ds = [r["B_d"]["cpu_ms"] / 1000 for r in rows if r["deck"] == d and "B_d" in r and r["B_d"]["cpu_ms"]]
        if ds:
            L.append("| %s | %.2f | %.1f | %.2f |" % (d, g_ms.get(d, 0) / 1000, mean(ds),
                                                     mean(ds) / ((ee_ms + g_ms.get(d, 0)) / 1000)))
    if a.json:
        report.cost = {"ee_ms": ee_ms, "g_ms": g_ms}

    # ---- (b) control mode vs the duel
    L.append("")
    L.append("## (b) Control mode's per-pair prediction vs the duel (EE race win by round %d)" % H)
    L.append("")
    L.append("Per deck: share of pairs EE wins. `cm` = control mode (chain E, v2 arm (d)); `none` = control mode with no "
             "control credit (W vs K); `S0lo` / `S0up` = the S0 open-loop block replay on control mode; arms = the "
             "duel. `B-cm` = the paired difference (se in brackets); `disc` = McNemar discordant pairs (cm win & duel "
             "loss / cm loss & duel win).")
    L.append("")
    hdr = ["deck", "n", "none", "cm", "S0lo", "S0up"] + arms + ["A-cm", "B-cm", "disc B"]
    L.append("| " + " | ".join(hdr) + " |")
    L.append("|" + "---|" * len(hdr))
    per_deck = {}
    for d in meta["decks"] + ["ALL (equal weight)"]:
        rs = [r for r in rows if r["deck"] == d] if d in meta["decks"] else None
        if rs is not None:
            cells = {"n": len(rs)}
            for k in ["none_win", "cm_win", "s0_lower", "s0_upper"] + arms:
                v = [r[k] for r in rs if r.get(k) is not None]
                cells[k] = mean(v) if v else float("nan")
            for arm in ("A", "B"):
                dd = [r[arm] - r["cm_win"] for r in rs if arm in r]
                cells[arm + "-cm"] = (mean(dd), sd(dd) / math.sqrt(len(dd)) if len(dd) > 1 else float("nan"))
            cells["disc"] = (sum(1 for r in rs if "B" in r and r["cm_win"] == 1 and r["B"] == 0),
                             sum(1 for r in rs if "B" in r and r["cm_win"] == 0 and r["B"] == 1))
            per_deck[d] = cells
        else:
            cells = {"n": sum(per_deck[x]["n"] for x in per_deck)}
            for k in ["none_win", "cm_win", "s0_lower", "s0_upper"] + arms:
                cells[k] = mean(per_deck[x][k] for x in per_deck if per_deck[x][k] == per_deck[x][k])
            for arm in ("A", "B"):
                m_ = mean(per_deck[x][arm + "-cm"][0] for x in per_deck)
                se_ = math.sqrt(sum(per_deck[x][arm + "-cm"][1] ** 2 for x in per_deck)) / len(per_deck)
                cells[arm + "-cm"] = (m_, se_)
            cells["disc"] = (sum(per_deck[x]["disc"][0] for x in per_deck), sum(per_deck[x]["disc"][1] for x in per_deck))
        line = [d, str(cells["n"])] + [pct(cells[k]) for k in ["none_win", "cm_win", "s0_lower", "s0_upper"] + arms]
        for arm in ("A", "B"):
            m_, se_ = cells[arm + "-cm"]
            line.append("%+.1f (%.1f)" % (100 * m_, 100 * se_))
        line.append("%d / %d" % cells["disc"])
        L.append("| " + " | ".join(line) + " |")
    past = [d for d, c in per_deck.items() if c["B-cm"][1] > 0 and abs(c["B-cm"][0]) > 2.5 * c["B-cm"][1]]
    L.append("")
    L.append("Decks with |B - cm| past 2.5 se: %s" % (", ".join(past) if past else "none"))
    # win15 vs win12
    L.append("")
    L.append("EE duel win share by round 15 (the duel horizon) beside by %d: %s" % (H, ", ".join(
        "%s %s/%s" % (arm, pct(mean(r[arm + "_15"] for r in rows if arm + "_15" in r)),
                      pct(mean(r[arm] for r in rows if arm in r))) for arm in arms)))
    # blocks searched vs rule on the rule subset
    if "Brule" in arms:
        sub = [r for r in rows if "Brule" in r and "B" in r]
        if sub:
            L.append("")
            L.append("### Blocks: searched (B) vs RulePlan (Brule), on the %d pairs that ran both" % len(sub))
            cb = [r["B_d"]["cpu_ms"] / 1000 for r in sub if r["B_d"]["cpu_ms"] is not None]
            cr = [r["Brule_d"]["cpu_ms"] / 1000 for r in sub if r["Brule_d"]["cpu_ms"] is not None]
            dd = [r["B"] - r["Brule"] for r in sub]
            L.append("* EE win share: searched %s, rule %s, paired diff %+.1f pp (se %.1f); pairs that differ: %d"
                     % (pct(mean(r["B"] for r in sub)), pct(mean(r["Brule"] for r in sub)), 100 * mean(dd),
                        100 * sd(dd) / math.sqrt(len(dd)), sum(1 for x in dd if x)))
            L.append("* CPU per duel: searched %.1f s, rule %.1f s (x%.2f); blocks searched per duel %.1f"
                     % (mean(cb), mean(cr), mean(cb) / mean(cr) if cr else float("nan"),
                        mean(r["B_d"]["blocks"] for r in sub)))
            L.append("* cm agreement: searched %s, rule %s (share of pairs where the duel equals control mode)"
                     % (pct(mean(1.0 if r["B"] == r["cm_win"] else 0.0 for r in sub)),
                        pct(mean(1.0 if r["Brule"] == r["cm_win"] else 0.0 for r in sub))))

    # ---- (c) predictability
    L.append("")
    L.append("## (c) Can EE's SOLO game predict the duel? (target: arm B win by %d; held-out by EE game)" % H)
    tgt = "B"
    rs = [r for r in rows if tgt in r]
    y = [r[tgt] for r in rs]
    groups = [r["ee_game"] for r in rs]
    decks = meta["decks"]

    def feat(r, which):
        v = []
        fe, fg = r["fe"], r["fg"]
        k = fg["k"]
        if "cm" in which:
            v += [float(r["cm_win"]), max(-6.0, min(6.0, k - r["E"])), fe["play"]]
        if "s0" in which:
            v += [float(r.get("s0_lower") or 0), max(-6.0, min(6.0, k - r.get("s0_lower_E", r["E"])))]
        if "ee" in which:
            v += [fe[x] for x in ("w", "won12", "n_eff", "first_eff", "lock_round", "has_lock", "dmg_by4",
                                  "dmg_by5", "dmg_by6", "max_attackers", "max_attacker_power")]
        if "g" in which:
            v += [fg[x] for x in ("k", "g_creatures_t3", "g_tough_t3", "g_creatures_t5", "g_tough_t5")]
            v += [k - fe["w"]]
        if "deck" in which:
            v += [1.0 if r["deck"] == d else 0.0 for d in decks[1:]]
        return v

    base_rate = mean(y)
    models = [("control mode race_win (no fit)", None, [float(r["cm_win"]) for r in rs]),
              ("S0 LOWER race_win (no fit)", None, [float(r.get("s0_lower") or 0) for r in rs]),
              ("constant (the base rate)", None, [base_rate] * len(rs))]
    fits = [("logit: control mode (cm_win, K-E, play)", ("cm",)),
            ("logit: control mode + S0 LOWER", ("cm", "s0")),
            ("logit: EE solo features + gauntlet K / board", ("ee", "g")),
            ("logit: all of the above", ("cm", "s0", "ee", "g")),
            ("logit: all + deck", ("cm", "s0", "ee", "g", "deck"))]
    L.append("")
    L.append("| model | held-out log loss | Brier | accuracy | AUC | max per-deck |bias| | mean per-deck |bias| |")
    L.append("|---|---|---|---|---|---|---|")
    results_c = {}
    for name, which, pr in models + [(n, w, None) for n, w in fits]:
        if pr is None:
            pr = grouped_cv([feat(r, which) for r in rs], y, groups)
        q = [min(1 - 1e-3, max(1e-3, x)) for x in pr]
        ll, br, acc = scores(q, y)
        bias = {}
        for d in decks:
            idx = [i for i, r in enumerate(rs) if r["deck"] == d]
            if idx:
                bias[d] = mean(pr[i] for i in idx) - mean(y[i] for i in idx)
        results_c[name] = {"pred": pr, "bias": bias, "ll": ll, "brier": br, "acc": acc}
        L.append("| %s | %.3f | %.3f | %s | %.3f | %.1f pp | %.1f pp |"
                 % (name, ll, br, pct(acc), auc(pr, y), 100 * max(abs(v) for v in bias.values()),
                    100 * mean(abs(v) for v in bias.values())))
    # per-deck bias of the best fitted cheap model vs control mode
    best = min((n for n, _ in fits), key=lambda n: results_c[n]["ll"])
    L.append("")
    L.append("Per-deck bias (predicted share - duel share), control mode vs the best cheap fit (`%s`):" % best)
    L.append("")
    L.append("| deck | duel B | cm bias | best-fit bias |")
    L.append("|---|---|---|---|")
    for d in decks:
        idx = [i for i, r in enumerate(rs) if r["deck"] == d]
        if idx:
            L.append("| %s | %s | %+.1f pp | %+.1f pp |" % (d, pct(mean(y[i] for i in idx)),
                                                         100 * results_c[models[0][0]]["bias"][d],
                                                         100 * results_c[best]["bias"][d]))
    # The se a mulligan generator would need: per EE game, the score = the mean over its pairs.
    L.append("")
    L.append("### What the cheap score buys a mulligan generator")
    by_g = defaultdict(list)
    for i, r in enumerate(rs):
        by_g[r["ee_game"]].append(i)
    pb = results_c[best]["pred"]
    gs = [g for g in by_g if len(by_g[g]) >= 3]
    sc = [mean(pb[i] for i in by_g[g]) for g in gs]
    du = [mean(y[i] for i in by_g[g]) for g in gs]
    cm = [mean(rs[i]["cm_win"] for i in by_g[g]) for g in gs]
    def corr(a_, b_):
        ma, mb = mean(a_), mean(b_)
        num = sum((x - ma) * (z - mb) for x, z in zip(a_, b_))
        den = math.sqrt(sum((x - ma) ** 2 for x in a_) * sum((z - mb) ** 2 for z in b_))
        return num / den if den else float("nan")
    L.append("* per EE game (%d games with >= 3 sampled pairs, mean %.1f pairs): corr(cheap score, duel share) = %.2f, "
             "corr(control mode, duel share) = %.2f" % (len(gs), mean(len(by_g[g]) for g in gs), corr(sc, du), corr(cm, du)))
    resid = [y[i] - pb[i] for i in range(len(y))]
    L.append("* per-pair residual sd of the cheap score %.3f (a Bernoulli duel outcome: %.3f); held-out pairs %d"
             % (sd(resid), math.sqrt(base_rate * (1 - base_rate)), len(y)))
    # Model error per EE game, net of the duel's own Bernoulli noise: E[(S_g - D_g)^2] = model_var + E[p(1-p)/n_g].
    noise = mean(du[i] * (1 - du[i]) / max(1, len(by_g[gs[i]]) - 1) for i in range(len(gs)))
    for label, pred in (("cheap score", sc), ("control mode", cm)):
        mse = mean((x - z) ** 2 for x, z in zip(pred, du))
        mvar = max(0.0, mse - noise)
        n_eq = base_rate * (1 - base_rate) / mvar if mvar > 0 else float("inf")
        L.append("* %s per EE game: MSE vs the duel share %.4f, of which duel sampling noise ~%.4f -> model error sd "
                 "%.3f; a duel estimate matches that precision with ~%.0f duels per EE game"
                 % (label, mse, noise, math.sqrt(mvar), n_eq))
    L.append("* a mulligan generator scores each candidate hand by S_g (no duel): its se over n hands is the score's "
             "own spread, sd(S_g) = %.3f over EE games, / sqrt(n); the duel route needs ~n_eq duels per hand for the "
             "same per-hand precision." % sd(sc))
    if a.json:
        json.dump({"rows": [{k: v for k, v in r.items() if not k.endswith("_d")} for r in rows],
                   "per_deck": {d: {k: v for k, v in c.items()} for d, c in per_deck.items()},
                   "models": {n: {k: v for k, v in m.items() if k != "pred"} for n, m in results_c.items()}},
                  open(a.json, "w"), indent=1, default=str)
    txt = "\n".join(L) + "\n"
    open(os.path.join(outdir, "report.md"), "w").write(txt)
    print(txt)
