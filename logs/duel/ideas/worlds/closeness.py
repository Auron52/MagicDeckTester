#!/usr/bin/env python3
"""Trigger rates of adaptive-futures closeness tests on recorded NC-K votes (idea-worlds).

Input: votes.py JSON (logs/duel/vote-adaptive-tools/votes.py). Per vote, the kept candidates are the rows scored on every
world (no None) and not dropped; the values are the FINAL per-world cells (after re-scores), an approximation of what
the escalation test sees after stage 2. Tests:
  margin1 : the built nck::HasContender (a rival within 1 world won, a different won set)
  paired(a): the proposed test -- a rival whose posterior P(rival's win rate >= leader's) >= a, from the paired
             discordant worlds (b = leader-only wins, c = rival-only wins): P = P(Binom(b+c+1, 1/2) <= c)
Also: the share of votes where every kept candidate wins NO world (closeness by win count is silent there).
Usage: python3 closeness.py votes.json [job_prefix_filter]
"""
import json, sys, math, collections
NW = 99
def p_rival(b, c):
    n = b + c + 1
    return sum(math.comb(n, i) for i in range(c + 1)) / 2 ** n
def analyze(rows, K, test):
    kept = [v for (key, v, dropped) in rows if not dropped and len(v) >= K and all(x is not None for x in v[:K])]
    if len(kept) < 2: return False
    wins = [[x != NW for x in v[:K]] for v in kept]
    agg = [(sum(w), -sum(v[:K])) for w, v in zip(wins, kept)]
    L = max(range(len(kept)), key=lambda i: agg[i])
    lw = wins[L]
    for i, w in enumerate(wins):
        if i == L: continue
        b = sum(1 for k in range(K) if lw[k] and not w[k]); c = sum(1 for k in range(K) if w[k] and not lw[k])
        if b == 0 and c == 0: continue
        if test[0] == 'margin':
            if sum(lw) - sum(w) <= test[1]: return True
        else:
            if p_rival(b, c) >= test[1]: return True
    return False
votes = json.load(open(sys.argv[1]))
flt = sys.argv[2] if len(sys.argv) > 2 else ''
tests = [('margin', 1), ('margin', 0), ('paired', 0.10), ('paired', 0.15), ('paired', 0.20), ('paired', 0.25), ('paired', 0.30)]
cnt = collections.Counter(); n = 0; nv = 0; allnw = 0
per_deck = collections.defaultdict(collections.Counter)
for v in votes:
    if flt and not v['job'].startswith(flt): continue
    if v['job'].startswith('AB__'): continue
    n += 1
    if not v.get('voted'): continue
    nv += 1
    K = v.get('K') or 8
    rows = [(r[0], r[1], r[2]) for r in v['rows'].values()]
    kept = [r for r in rows if not r[2] and len(r[1]) >= K and all(x is not None for x in r[1][:K])]
    if kept and all(all(x == NW for x in r[1][:K]) for r in kept): allnw += 1
    parts = v['job'].split('__'); deck = parts[1] if v.get('side') == 'A' else parts[2]
    for t in tests:
        if analyze(rows, K, t):
            cnt[t] += 1; per_deck[deck][t] += 1
    per_deck[deck]['n'] += 1
print(f"decisions={n} votes={nv} all-no-win votes={allnw} ({allnw/max(1,nv):.0%} of votes)")
for t in tests:
    print(f"  {t[0]}({t[1]}): {cnt[t]} votes = {cnt[t]/max(1,n):.1%} of decisions, {cnt[t]/max(1,nv):.1%} of votes")
print("per deck (share of that deck's votes): " + ", ".join(f"{d} n={c['n']} m1={c[('margin',1)]/c['n']:.0%} p.2={c[('paired',0.2)]/c['n']:.0%}" for d, c in sorted(per_deck.items())))
