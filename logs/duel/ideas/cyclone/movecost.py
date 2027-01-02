#!/usr/bin/env python3
"""Per-half-turn / per-vote cost breakdown of the set-11 duel batch, Cyclone-focused.

Reads batch.err (read only). Usage: movecost.py <batch.err> [--all]
[duel-turn] = one side's whole half-turn: cpu_ms (everything), dev_ms (that side's forecasts of the OPPONENT:
main K games + counterfactual games). own = cpu - dev (the side's own NC-K votes / world searches / windows).
[duel-dev] by=X = the main forecasts alone (X forecasting the opponent), so CF = dev - main.
[nc-k]/[wp-k] = one vote each; seed digit 4 '1' = side A, '0' = side B (e.g. 1151../1161.. = A); T = round.
"""
import re, sys, statistics as st
from collections import defaultdict

path = sys.argv[1]
turn_re = re.compile(r'^\[duel-turn\] job=(\S+) gi=\d+ round=(\d+) side=([AB]) .*?cpu_ms=(\d+) dev_ms=(\d+)')
dev_re = re.compile(r'^\[duel-dev\] job=(\S+) gi=\d+ round=(\d+) by=([AB]) .*cpu_ms=(\d+)')
vote_re = re.compile(r'^\[(nc-k|wp-k)\] seed=(\d+) T(\d+) .*?job=(\S+)')
extra_re = re.compile(r'extra_units=(\d+)')
cands_re = re.compile(r'cands=(\d+)')
rounds_re = re.compile(r' rounds=(\d+)')

turns = {}
mains = {}
votes = defaultdict(list)
for line in open(path, errors='replace'):
    m = turn_re.match(line)
    if m:
        job, r, s, cpu, dev = m.group(1), int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))
        turns[(job, r, s)] = (cpu, dev)
        continue
    m = dev_re.match(line)
    if m:
        mains[(m.group(1), int(m.group(2)), m.group(3))] = int(m.group(4))
        continue
    m = vote_re.match(line)
    if m:
        kind, seed, T, job = m.group(1), m.group(2), int(m.group(3)), m.group(4)
        side = 'A' if seed[3] == '1' else 'B'
        e = extra_re.search(line); c = cands_re.search(line); rr = rounds_re.search(line)
        votes[(job, T, side)].append((kind, int(c.group(1)) if c else 0, int(rr.group(1)) if rr else 0,
                                      int(e.group(1)) if e else 0))


def decks(job):
    t = job.split('__')
    if t[0] == 'AB':
        return t[1], t[2], t[3]
    return t[0], t[1], t[2]


def q(xs, p):
    if not xs:
        return 0
    xs = sorted(xs)
    i = min(len(xs) - 1, int(round(p * (len(xs) - 1))))
    return xs[i]


def summ(label, xs):
    if not xs:
        print(f'{label:58s} n=0')
        return
    xs = [x / 1000 for x in xs]
    over60 = sum(1 for x in xs if x > 60)
    print(f'{label:58s} n={len(xs):4d} med={st.median(xs):9.1f}s p90={q(xs,.9):9.1f}s max={max(xs):9.1f}s '
          f'sum={sum(xs)/3600:8.1f}h >60s={over60}')


# ---- per (deck, opponent) half-turn costs
own_turn = defaultdict(list)      # (me, opp) -> cpu_ms
own_own = defaultdict(list)       # (me, opp) -> cpu - dev
own_dev = defaultdict(list)       # (me, opp) -> dev
own_main = defaultdict(list)      # (me, opp) -> main forecasts
per_vote = defaultdict(list)      # (me, opp) -> own/(votes) per half-turn
nvotes = defaultdict(list)
total_cpu = 0
cpu_by_pair = defaultdict(int)
for (job, r, s), (cpu, dev) in turns.items():
    fam, A, B = decks(job)
    me, opp = (A, B) if s == 'A' else (B, A)
    own_turn[(me, opp)].append(cpu)
    own_own[(me, opp)].append(max(0, cpu - dev))
    own_dev[(me, opp)].append(dev)
    mm = mains.get((job, r, s))
    if mm is not None:
        own_main[(me, opp)].append(mm)
    v = votes.get((job, r, s), [])
    nvotes[(me, opp)].append(len(v))
    if v:
        per_vote[(me, opp)].append(max(0, cpu - dev) / len(v))
    total_cpu += cpu
    cpu_by_pair[tuple(sorted((A, B)))] += cpu

print(f'total half-turns {len(turns)}, total cpu {total_cpu/3.6e6:.1f} h')
for k, v in sorted(cpu_by_pair.items(), key=lambda kv: -kv[1]):
    print(f'  pairing {k[0]:8s}-{k[1]:8s} cpu {v/3.6e6:8.1f} h  {100*v/total_cpu:5.1f}%')
print()
decks_all = sorted({k[0] for k in own_turn})
print('== whole half-turn cpu (cpu_ms), per side deck vs opponent')
for me in decks_all:
    for opp in decks_all:
        if (me, opp) in own_turn:
            summ(f'{me} vs {opp}: half-turn cpu', own_turn[(me, opp)])
print()
print('== own search (cpu - dev) per half-turn')
for me in decks_all:
    for opp in decks_all:
        if (me, opp) in own_own:
            summ(f'{me} vs {opp}: own search', own_own[(me, opp)])
print()
print('== dev (forecasting the OPPONENT: main + counterfactual) per half-turn')
for me in decks_all:
    for opp in decks_all:
        if (me, opp) in own_dev:
            summ(f'{me} forecasting {opp}: dev', own_dev[(me, opp)])
print()
print('== main forecasts only ([duel-dev]) per half-turn')
for me in decks_all:
    for opp in decks_all:
        if (me, opp) in own_main:
            summ(f'{me} forecasting {opp}: main fc', own_main[(me, opp)])
print()
print('== own search per VOTE (own / #votes in that half-turn; half-turns with >=1 vote)')
for me in decks_all:
    for opp in decks_all:
        if (me, opp) in per_vote:
            nv = nvotes[(me, opp)]
            summ(f'{me} vs {opp}: own/vote (votes/ht med {st.median(nv)} max {max(nv)})', per_vote[(me, opp)])

# ---- Cyclone-only detail: biggest half-turns
print()
print('== top 25 half-turns involving Cyclone (by cpu)')
rows = []
for (job, r, s), (cpu, dev) in turns.items():
    fam, A, B = decks(job)
    if 'Cyclone' not in (A, B):
        continue
    me = A if s == 'A' else B
    mm = mains.get((job, r, s), -1)
    v = votes.get((job, r, s), [])
    rows.append((cpu, job, r, s, me, dev, mm, len(v), sum(x[3] for x in v), max([x[1] for x in v] or [0])))
rows.sort(reverse=True)
for cpu, job, r, s, me, dev, mm, nv, ex, mc in rows[:25]:
    cf = dev - mm if mm >= 0 else -1
    print(f'{job:36s} r{r} {s} {me:8s} cpu={cpu/1000:8.0f}s dev={dev/1000:8.0f}s main={mm/1000:7.0f}s '
          f'cf={cf/1000:8.0f}s own={(cpu-dev)/1000:6.0f}s votes={nv} maxcands={mc} extraMu={ex/1e6:.1f}')
