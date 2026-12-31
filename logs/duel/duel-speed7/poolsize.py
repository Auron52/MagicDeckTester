#!/usr/bin/env python3
"""poolsize.py: permissive pool sizes from existing speed5/6 traces (no new runs).
Per pool, the per-search demand d (priced ms) is fitted as log-normal by maximum likelihood with RIGHT-CENSORING (a cut
search only says d >= its cap), and the share at the p95 of d is converted to a _MULT: fixed shares scale linearly with
the pool, share = MULT x budget / planned_searches, so MULT_95 = p95(d) x planned / budget_ms."""
import re, math, sys, statistics, collections
S = '/workspaces/MagicDeckTester/build/scratch'
KV = re.compile(r'(\w+)=(\S+)')
def kv(l): return dict(KV.findall(l))
def lines(p, tag):
    for l in open(p, errors='replace'):
        if l.startswith(tag): yield kv(l)
Z95 = 1.6448536
def ncdf(z): return 0.5 * (1 + math.erf(z / math.sqrt(2)))
def fit(exact, cens):
    """Censored log-normal MLE (grid over sigma, Newton-free): exact values and lower bounds (censored)."""
    le = [math.log(max(x, 1.0)) for x in exact]; lc = [math.log(max(x, 1.0)) for x in cens]
    best = None
    allv = le + lc
    m0 = statistics.mean(allv)
    for mu10 in range(int((m0 - 3) * 50), int((m0 + 4) * 50)):
        mu = mu10 / 50
        for s100 in range(10, 400, 2):
            s = s100 / 100
            ll = sum(-math.log(s) - 0.5 * ((x - mu) / s) ** 2 for x in le)
            ll += sum(math.log(max(1e-300, 1 - ncdf((x - mu) / s))) for x in lc)
            if best is None or ll > best[0]: best = (ll, mu, s)
    return best[1], best[2]
def report(name, exact, cens, planned, budget_ms, cur_mult):
    mu, s = fit(exact, cens)
    p95 = math.exp(mu + Z95 * s); p50 = math.exp(mu)
    m95 = p95 * planned / budget_ms
    print(f'{name}: n={len(exact)+len(cens)} (cut {len(cens)}) lognormal mu={mu:.2f} sigma={s:.2f} -> p50 {p50/1e3:.1f} s, '
          f'p95 {p95/1e3:.1f} s per search; planned {planned} searches -> MULT_95 = {m95:.0f} budgets (now {cur_mult})')
    return m95
BUD = 2250.0   # one decision budget in priced ms (90,000 units x 25 us); the window budget is the same at these settings
# --- vote searches: every [duel-prv] (diag runs, R's env: vote pool at 4K, fixed shares) -------------------------------
ex, ce, ratio_ex, ratio_ce = [], [], [], []
for d in ('duel-speed5/diag_cyc', 'duel-speed5/diag_mburn'):
    for r in lines(f'{S}/{d}/batch.err', '[duel-prv]'):
        sp, cap = int(r['spent_ms']), int(r['cap_ms'])
        (ce if r['cut'] == '1' else ex).append(sp)
        (ratio_ce if r['cut'] == '1' else ratio_ex).append(sp / cap)
# The scale-free form: d / cap (cap = the search's fixed share at MULT 32), so MULT_95 = 32 x p95(d / cap).
mu, s = fit([x * 1000 for x in ratio_ex], [x * 1000 for x in ratio_ce])
r95 = math.exp(mu + Z95 * s) / 1000
print(f'vote (diag prv, d/cap): n={len(ratio_ex)+len(ratio_ce)} cut {len(ratio_ce)}; p95(d/cap) = {r95:.2f} -> MULT_95 = {32*r95:.0f} (now 32)')
# Cross-check on panel S (794 searches, 122 cut at their share): the fitted sigma, scaled to S's cut fraction.
tot = cut = 0
for r in lines(f'{S}/duel-speed6/panelS/batch.err', '[duel-dcost]'):
    if r['units'] == '0': continue
    tot += int(r.get('vote_searches', 0)); cut += int(r.get('vote_cut', 0))
pc = cut / max(1, tot)
# P(d/cap > 1) = pc  =>  (0 - mu_S)/s = z(1-pc);  p95 = exp(mu_S + 1.645 s)
lo, hi = -5.0, 5.0
for _ in range(80):
    mid = (lo + hi) / 2
    if 1 - ncdf(mid) > pc: lo = mid
    else: hi = mid
zc = mid
r95S = math.exp(s * (Z95 - zc))
print(f'vote (panel S cross-check): {cut}/{tot} searches cut ({100*pc:.1f}%) -> with sigma {s:.2f}: p95(d/cap) = {r95S:.2f} -> MULT_95 = {32*r95S:.0f}')
# --- full executor searches under their OWN ceiling (uncensored but for the 225 s cap): world 0 + the chooser's n x K ----
w0, choos = [], []
for d in ('duel-speed5/diag_cyc', 'duel-speed5/diag_mburn'):
    rows = [ln for ln in open(f'{S}/{d}/batch.err', errors='replace') if ln.startswith('[duel-pr]') or ln.startswith('[duel-dcost]')]
    after_vote = False
    run = []
    for ln in rows:
        r = kv(ln)
        if ln.startswith('[duel-dcost]'):
            # the first 225 s root of a decision is world 0; the ones after it (before the dcost line) are chooser roots
            if run: w0.append(run[0]); choos.extend(run[1:])
            run = []
            continue
        if r['limit_ms'] == '225000' and r['site'] == 'fs': run.append(int(r['spent_ms']))
    if run: w0.append(run[0]); choos.extend(run[1:])
# S0 (world 0 NOT pooled there): world 0's priced = priced_ms - vote_priced_ms of the decision (chooser roots included
# when the decision's line ran one, so this is an upper bound per decision).
w0S0 = []
for r in lines(f'{S}/duel-speed6/panelS0/batch.err', '[duel-dcost]'):
    if r['units'] == '0' or 'vote_priced_ms' not in r: continue
    w0S0.append(max(1, int(r['priced_ms']) - int(r['vote_priced_ms'])))
cap_w0 = [x for x in w0 if x >= 225000]; ex_w0 = [x for x in w0 if x < 225000]
print(f'world 0 (diag pr): {sorted(w0)}')
print(f'world 0 (S0 priced - vote_priced, ms): n={len(w0S0)} p50 {statistics.median(w0S0)} max {max(w0S0)} sorted {sorted(w0S0)}')
report('W0 (diag + S0 combined)', ex_w0 + w0S0, cap_w0, 16, BUD, '1 share of the 2K first phase at 4K = 32')
print(f'chooser roots (diag_cyc, 2 options x K=8, one call): {choos}')
report('outcome / draw-spell chooser (diag_cyc)', choos, [], 16, BUD, '4K = 32')
# --- window leaves: [budget-bind] window_leaf (cut) + [duel-win] totals (pool spent, leaves, cut) in panel S -------------
wl_cut, wl_ex = [], []
binds = collections.defaultdict(list)
for r in lines(f'{S}/duel-speed6/panelS/batch.err', '[budget-bind]'):
    if r['what'] == 'window_leaf': binds[r['job']].append(int(r['spent_ms']))
for r in lines(f'{S}/duel-speed6/panelS/batch.err', '[duel-win]'):
    cuts = binds[r['job']]; n = int(r['leaves']); spent = int(r['spent_ms'])
    rest = spent - sum(cuts); m = n - len(cuts)
    wl_cut += cuts
    wl_ex += [rest / max(1, m)] * m   # uncut leaves: only their mean is known
    print(f"window {r['job']}: pool {r['pool_ms']} spent {spent} leaves {n} cut {len(cuts)} (cut spent {sum(cuts)}, uncut mean {rest/max(1,m):.0f})")
report('window leaves (panel S, 2 windows)', wl_ex, wl_cut, 16, BUD, '32')
