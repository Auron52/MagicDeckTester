#!/usr/bin/env python3
"""spd-model shared helpers: load extracted decisions, map worlds to candidates, a pure-Python logistic regression
(no numpy on the box), grouped CV, AUC / calibration. docs/design/duel-spd-model.md."""
import json
import math
import random

NW = 99


def load(paths, k_exact=8, dedupe=True):
    rows, seen = [], set()
    for p in paths:
        for ln in open(p):
            r = json.loads(ln)
            ws = r["worlds"]
            if k_exact and (len(ws) != k_exact or any(w.get("adaptive") for w in ws)):
                continue
            if dedupe:   # the MBurn main-2 re-entry loop repeats one vote 54-63x in one step (defect I2): keep one
                sig = (r["set"], r["job"], r["seq"], tuple((w["prop"], w["wt"]) for w in ws))
                if sig in seen:
                    continue
                seen.add(sig)
            parts = r["job"].split("__")
            r["deal"] = r["set"] + ":" + "__".join(parts[-3:])
            mask_unscored(r)
            rows.append(r)
    return rows


def mask_unscored(r):
    """The vote table prints unscored cells past a bound cut as '-' or 'nw': keep a value only where the cell is known
    (the world's own proposal, or a logged restricted search). Idempotent; returns the share of known cells kept."""
    v = r.get("vote")
    if v is None or v.get("_masked"):
        return
    cells = {tuple(c) for c in r["cells"]}
    ws = r["worlds"]
    for x in v["cands"]:
        for k in range(len(x["vals"])):
            t = x["vals"][k]
            if t is None:
                continue
            own = k < len(ws) and ws[k]["prop"] != "<none>" and ws[k]["wt"] == t and (x["c"], k) not in cells
            if (x["c"], k) not in cells and not own:
                x["vals"][k] = None
    v["_masked"] = True


def world_cands(r):
    """world k -> candidate index of its own proposal (None = no win / unmapped); played index; mapping quality."""
    ws = r["worlds"]
    v = r["vote"]
    if v is None:
        wc = [0 if w["prop"] != "<none>" else None for w in ws]
        return wc, 0, True
    cells = {tuple(c) for c in r["cells"]}
    cands = v["cands"]
    wc = []
    ok = True
    for k, w in enumerate(ws):
        if w["prop"] == "<none>":
            wc.append(None)
            continue
        own = [c["c"] for c in cands if k < len(c["vals"]) and c["vals"][k] is not None
               and c["vals"][k] == w["wt"] and (c["c"], k) not in cells]
        if not own:
            ok = False
            wc.append(None)
        else:
            wc.append(min(own))
    return wc, v["played"], ok


def cand_wins(r, c, optimistic=True):
    """Worlds won by candidate c in the K table (unscored cells: win if optimistic, no win otherwise)."""
    v = r["vote"]
    if v is None:
        return None
    for x in v["cands"]:
        if x["c"] == c:
            return sum(1 for t in x["vals"] if (t is None and optimistic) or (t is not None and t != NW))
    return None


# ---------------- logistic regression (pure Python, L2, Newton via IRLS on small feature counts) ----------------

def standardise(X):
    n, d = len(X), len(X[0])
    mu = [sum(x[j] for x in X) / n for j in range(d)]
    sd = [math.sqrt(sum((x[j] - mu[j]) ** 2 for x in X) / n) or 1.0 for j in range(d)]
    return mu, sd


def apply_std(X, mu, sd):
    return [[(x[j] - mu[j]) / sd[j] for j in range(len(mu))] + [1.0] for x in X]


def solve(A, b):
    n = len(b)
    M = [A[i][:] + [b[i]] for i in range(n)]
    for i in range(n):
        p = max(range(i, n), key=lambda r: abs(M[r][i]))
        M[i], M[p] = M[p], M[i]
        piv = M[i][i] if abs(M[i][i]) > 1e-12 else 1e-12
        for r in range(n):
            if r != i:
                f = M[r][i] / piv
                if f:
                    for c in range(i, n + 1):
                        M[r][c] -= f * M[i][c]
    return [M[i][n] / (M[i][i] if abs(M[i][i]) > 1e-12 else 1e-12) for i in range(n)]


def sig(z):
    if z < -40:
        return 0.0
    if z > 40:
        return 1.0
    return 1.0 / (1.0 + math.exp(-z))


def fit_logit(X, y, l2=1.0, iters=12):
    mu, sd = standardise(X)
    Z = apply_std(X, mu, sd)
    d = len(Z[0])
    w = [0.0] * d
    for _ in range(iters):
        g = [0.0] * d
        H = [[0.0] * d for _ in range(d)]
        for z, t in zip(Z, y):
            p = sig(sum(a * b for a, b in zip(w, z)))
            e = p - t
            s = max(p * (1 - p), 1e-6)
            for i in range(d):
                g[i] += e * z[i]
                zi = s * z[i]
                Hi = H[i]
                for j in range(i, d):
                    Hi[j] += zi * z[j]
        for i in range(d):
            for j in range(i):
                H[i][j] = H[j][i]
            if i < d - 1:
                H[i][i] += l2
                g[i] += l2 * w[i]
        step = solve(H, g)
        w = [a - b for a, b in zip(w, step)]
    return {"w": w, "mu": mu, "sd": sd}


def predict(m, X):
    Z = apply_std(X, m["mu"], m["sd"])
    return [sig(sum(a * b for a, b in zip(m["w"], z))) for z in Z]


def grouped_folds(groups, k=5, seed=7):
    ug = sorted(set(groups))
    rnd = random.Random(seed)
    rnd.shuffle(ug)
    fold_of = {g: i % k for i, g in enumerate(ug)}
    return [fold_of[g] for g in groups]


def cv_predict(X, y, groups, k=5, l2=1.0):
    folds = grouped_folds(groups, k)
    out = [0.0] * len(y)
    for f in range(k):
        tr = [i for i in range(len(y)) if folds[i] != f]
        te = [i for i in range(len(y)) if folds[i] == f]
        if not te or len(set(y[i] for i in tr)) < 2:
            continue
        m = fit_logit([X[i] for i in tr], [y[i] for i in tr], l2)
        for i, p in zip(te, predict(m, [X[i] for i in te])):
            out[i] = p
    return out


def auc(p, y):
    pos = [a for a, t in zip(p, y) if t]
    neg = [a for a, t in zip(p, y) if not t]
    if not pos or not neg:
        return float("nan")
    allv = sorted([(a, 1) for a in pos] + [(a, 0) for a in neg])
    # rank-sum with ties
    ranks = {}
    i = 0
    while i < len(allv):
        j = i
        while j < len(allv) and allv[j][0] == allv[i][0]:
            j += 1
        for q in range(i, j):
            ranks.setdefault(q, (i + j + 1) / 2.0)
        i = j
    rs = sum(ranks[q] for q, (a, t) in enumerate(allv) if t)
    return (rs - len(pos) * (len(pos) + 1) / 2.0) / (len(pos) * len(neg))


def brier(p, y):
    return sum((a - t) ** 2 for a, t in zip(p, y)) / max(1, len(y))


def calib_table(p, y, bins=(0, .5, .8, .9, .95, .98, .99, 1.0001)):
    rows = []
    for lo, hi in zip(bins, bins[1:]):
        ix = [i for i, a in enumerate(p) if lo <= a < hi]
        if ix:
            rows.append((lo, hi, len(ix), sum(p[i] for i in ix) / len(ix), sum(y[i] for i in ix) / len(ix)))
    return rows


def threshold_for_precision(p, y, target):
    """Lowest threshold whose selected set (p >= thr) has precision >= target (scan from the top)."""
    order = sorted(range(len(p)), key=lambda i: -p[i])
    best, tp, n = None, 0, 0
    for i in order:
        n += 1
        tp += y[i]
        if tp / n >= target:
            best = p[i]
    return best


# ---------------- candidate keys ----------------

_LANDS = None


def land_names(cards_json="/workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json"):
    global _LANDS
    if _LANDS is None:
        try:
            data = json.load(open(cards_json))
            _LANDS = {c["name"] for c in data.get("cards", []) if "Land" in c.get("types", [])}
        except Exception:
            _LANDS = set()
    return _LANDS


def material(key):
    """The non-land cards a candidate key casts / activates (land drop, fetch cracks, targets and tags stripped)."""
    import re
    lands = land_names()
    out = []
    for it in key.split(" + "):
        it = it.strip()
        if not it or it.startswith("land=") or it == "<pass>":
            continue
        it = re.sub(r"^\d+:", "", it)
        it = re.split(r" #|@|>| dig|\(x", it)[0].strip()
        if it and it not in lands:
            out.append(it)
    return tuple(sorted(out))


def cand_key(r, c):
    v = r["vote"]
    if v is None:
        return None
    for x in v["cands"]:
        if x["c"] == c:
            return x["key"]
    return None
