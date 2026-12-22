#!/usr/bin/env python3
"""Data probe for a learned duel value function (deliverable 3).

Positions = the start of every side's turn in every traced decided duel (inv.jsonl). Perspective = the side to move
(X). Label = X won the game. Features: life both sides, board power/toughness both sides (printed P/T; an Opalescence
controller's other non-Aura enchantments count as MV/MV creatures), creature counts, cards in hand, lands, round,
on-the-play, and the matchup (X deck, Y deck one-hot). Split by DEAL (A seed, B seed) so A/B arms of one deal never
straddle train and test. Logistic regression by plain Newton/IRLS with an L2 ridge (numpy only).

Usage: value_probe.py inv.jsonl cards.json out_prefix"""
import json, sys, re, collections, hashlib, math, os
SMALLSET = {'Enchanted Evening', 'Stompy Surprise', 'Merfolk', 'Unpredictable Cyclone', 'Burn', 'Midrange Burn'}

inv = [json.loads(l) for l in open(sys.argv[1])]
cards = {c["name"]: c for c in json.load(open(sys.argv[2]))["cards"]} if isinstance(json.load(open(sys.argv[2])), dict) and "cards" in json.load(open(sys.argv[2])) else None
if cards is None:
    raw = json.load(open(sys.argv[2]))
    lst = raw[list(raw)[0]] if isinstance(raw, dict) else raw
    cards = {c["name"]: c for c in lst}
OUT = sys.argv[3]

def mv(c):
    m = c.get("mana_cost") or ""
    n = 0
    for t in re.findall(r"\{([^}]*)\}", m):
        n += int(t) if t.isdigit() else (0 if t in ("X",) else 1)
    return n

def board_stats(bf):
    names = [p["cardName"] for p in bf]
    opal = any(n == "Opalescence" for n in names)
    pw = tg = cr = lands = 0
    for p in bf:
        c = cards.get(p["cardName"]) or cards.get(p["cardName"].split(" //")[0])
        if p.get("isLand"):
            lands += 1
        if c is None:
            continue
        types = c.get("types", [])
        if "Creature" in types:
            try:
                pw += int(c.get("power") or 0); tg += int(c.get("toughness") or 0)
            except (TypeError, ValueError):
                pass
            cr += 1
        elif opal and "Enchantment" in types and "Aura" not in c.get("subtypes", []) and p["cardName"] != "Opalescence":
            pw += mv(c); tg += mv(c); cr += 1
    return pw, tg, cr, lands

SHORT = {}
def deck_id(d):
    return SHORT.setdefault(d, len(SHORT))

rows = []
for r in inv:
    if r["winner"] not in ("A", "B") or r["A"] == "?":
        continue
    if os.environ.get("SMALL") and not (r["A"] in SMALLSET and r["B"] in SMALLSET):
        continue
    try:
        g = json.load(open(r["file"]))
    except Exception:
        continue
    deal = hashlib.md5(("%s|%s|%s|%s" % (r["A"], r["B"], g["sides"]["A"]["seed"], g["sides"]["B"]["seed"])).encode()).hexdigest()
    for s in g["steps"]:
        if s.get("kind") != "TURN" or s.get("actor") not in ("A", "B"):
            continue
        X = s["actor"]; Y = "B" if X == "A" else "A"
        bx, by = s["boards"][X], s["boards"][Y]
        px, tx, cx, lx = board_stats(bx.get("battlefield", []))
        py, ty, cy, ly = board_stats(by.get("battlefield", []))
        rows.append(dict(deal=deal, xdeck=r[X], ydeck=r[Y], round=s.get("round", 0), lifex=bx["life"], lifey=by["life"],
                         px=px, tx=tx, cx=cx, lx=lx, py=py, ty=ty, cy=cy, ly=ly,
                         hx=len(bx.get("hand", [])), hy=len(by.get("hand", [])),
                         play=1 if g["sides"][X].get("onPlay") else 0, win=1 if r["winner"] == X else 0,
                         nsteps_left=0, job=r["job"]))
print("positions", len(rows), "games", len(set((r["job"], r["deal"]) for r in rows)), "deals", len(set(r["deal"] for r in rows)))
decks = sorted(set(r["xdeck"] for r in rows) | set(r["ydeck"] for r in rows))

def feats(r, kind):
    lx, ly = max(r["lifex"], 0), max(r["lifey"], 0)
    base = [1.0]
    if kind in ("life", "full"):
        base += [lx / 20, ly / 20, math.log1p(lx), math.log1p(ly)]
    if kind == "full":
        base += [r["px"] / 10, r["tx"] / 10, r["py"] / 10, r["ty"] / 10, r["cx"] / 5, r["cy"] / 5,
                 r["hx"] / 7, r["hy"] / 7, r["lx"] / 7, r["ly"] / 7, r["round"] / 10, r["play"],
                 # clocks: turns for each side's board to kill the other (capped)
                 min(lx / max(r["py"], 1), 10) / 10, min(ly / max(r["px"], 1), 10) / 10]
    # matchup prior: X deck one-hot and Y deck one-hot
    base += [1.0 if r["xdeck"] == d else 0.0 for d in decks[1:]]
    base += [1.0 if r["ydeck"] == d else 0.0 for d in decks[1:]]
    return base

def solve(A, b):
    n = len(b); M = [row[:] + [b[i]] for i, row in enumerate(A)]
    for c in range(n):
        piv = max(range(c, n), key=lambda r: abs(M[r][c])); M[c], M[piv] = M[piv], M[c]
        for r in range(c + 1, n):
            f = M[r][c] / M[c][c]
            if f:
                Mr, Mc = M[r], M[c]
                for k in range(c, n + 1):
                    Mr[k] -= f * Mc[k]
    x = [0.0] * n
    for c in range(n - 1, -1, -1):
        x[c] = (M[c][n] - sum(M[c][k] * x[k] for k in range(c + 1, n))) / M[c][c]
    return x

def sig(z):
    return 1 / (1 + math.exp(-max(min(z, 30), -30)))

def fit(X, y, lam=float(os.environ.get('LAM', '1.0')), it=12):
    d = len(X[0]); w = [0.0] * d
    for _ in range(it):
        g = [lam * wi for wi in w]
        H = [[lam if i == j else 0.0 for j in range(d)] for i in range(d)]
        for xi, yi in zip(X, y):
            p = sig(sum(a * b for a, b in zip(xi, w)))
            e = p - yi; v = p * (1 - p)
            nz = [(k, a) for k, a in enumerate(xi) if a != 0.0]
            for k, a in nz:
                g[k] += e * a
                Hk = H[k]; av = a * v
                for m, b2 in nz:
                    Hk[m] += av * b2
        step = solve(H, g)
        w = [wi - si for wi, si in zip(w, step)]
        if max(abs(si) for si in step) < 1e-7:
            break
    return w

def auc(p, y):
    o = sorted(range(len(p)), key=lambda i: p[i]); ranks = [0] * len(p)
    for r, i in enumerate(o): ranks[i] = r + 1
    n1 = sum(y); n0 = len(y) - n1
    return (sum(ranks[i] for i in range(len(y)) if y[i] == 1) - n1 * (n1 + 1) / 2) / (n1 * n0)

deals = sorted(set(r["deal"] for r in rows))
test_deals = set(d for d in deals if int(d[:4], 16) % 4 == 0)
tr = [r for r in rows if r["deal"] not in test_deals]
te = [r for r in rows if r["deal"] in test_deals]
print("train positions", len(tr), "test positions", len(te), "test deals", len(test_deals))
report = []
for kind in ("prior", "life", "full"):
    Xtr = [feats(r, kind) for r in tr]; ytr = [r["win"] for r in tr]
    Xte = [feats(r, kind) for r in te]; yte = [r["win"] for r in te]
    w = fit(Xtr, ytr)
    p = [min(max(sig(sum(a * b for a, b in zip(x, w))), 1e-6), 1 - 1e-6) for x in Xte]
    ll = -sum(yy * math.log(pp) + (1 - yy) * math.log(1 - pp) for pp, yy in zip(p, yte)) / len(p)
    br = sum((pp - yy) ** 2 for pp, yy in zip(p, yte)) / len(p)
    a = auc(p, yte)
    bins = []
    for b in range(10):
        lo = b / 10
        idx = [i for i in range(len(p)) if lo <= p[i] < lo + 0.1]
        if idx:
            bins.append((lo, len(idx), round(sum(p[i] for i in idx) / len(idx), 3), round(sum(yte[i] for i in idx) / len(idx), 3)))
    rb = []
    for lo, hi in ((1, 2), (3, 4), (5, 6), (7, 9), (10, 15)):
        idx = [i for i in range(len(te)) if lo <= te[i]["round"] <= hi]
        ys = [yte[i] for i in idx]
        if len(idx) > 20 and 0 < sum(ys) < len(ys):
            rb.append((f"{lo}-{hi}", len(idx), round(sum((p[i] - yte[i]) ** 2 for i in idx) / len(idx), 4), round(auc([p[i] for i in idx], ys), 3)))
    report.append(dict(model=kind, test_logloss=round(ll, 4), test_brier=round(br, 4), test_auc=round(a, 3),
                       calibration=bins, by_round=rb, n_features=len(Xtr[0])))
    if kind == "full":
        names = ["bias", "lifeX/20", "lifeY/20", "log1p lifeX", "log1p lifeY", "powX", "tghX", "powY", "tghY", "crX", "crY",
                 "handX", "handY", "landsX", "landsY", "round", "onplay", "Yclock_on_X", "Xclock_on_Y"]
        names += ["X=" + d for d in decks[1:]] + ["Y=" + d for d in decks[1:]]
        report[-1]["weights"] = {n: round(v, 3) for n, v in zip(names, w)}
    print(kind, "done", flush=True)
json.dump(dict(positions=len(rows), train=len(tr), test=len(te), decks=decks, models=report), open(OUT + ".json", "w"), indent=1)
for m in report:
    print(m["model"], "logloss", m["test_logloss"], "brier", m["test_brier"], "auc", m["test_auc"])
    print("  calib (bin, n, mean p, observed):", m["calibration"])
    print("  by round (rounds, n, brier, auc):", m["by_round"])
