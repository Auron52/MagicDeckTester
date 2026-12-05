#!/usr/bin/env python3
"""exp6 (tenth duel agent, 2026-12-05): the forecast fix and the land tie order against RDW, ONE pooled batch.
Base = exp5's RDW (race on, respond on, develop on). Arms:
  C  = RDW with develop_alt off (the exp5 forecast; on the rebased binary: control),
  A  = develop_alt on (counterfactual forecasts: removing an engine changes the forecast),
  AF = A + a_land_free_first on (EE's searched shock pay: enter TAPPED is enumerated first, so a tie keeps the life).
Pairs: set 1 = exp5's 1,600 pairs (paired with exp5's RDW), set 2 = 1,600 NEW pairs (100 per deck, e in 0..199,
g in 0..19, not in set 1; seed 20261205): larger sample, se/sqrt(2)."""
import json, sys, copy, collections, random
src, dst = sys.argv[1], sys.argv[2]
m = json.load(open(src))
base = [j for j in m['jobs'] if j['name'].startswith('RDW__')]
used = collections.defaultdict(set)
for j in base:
    _, deck, pair = j['name'].split('__'); used[deck].add(pair)
rng = random.Random(20261205)
jobs = []
for j in base:
    _, deck, pair = j['name'].split('__')
    jobs.append((deck, pair, j))
tmpl = {}
for deck, pair, j in jobs: tmpl.setdefault(deck, j)
for deck in sorted(used):
    new = set()
    while len(new) < 100:
        e, g = rng.randrange(200), rng.randrange(20)
        p = f'e{e:03d}_g{g:02d}'
        if p in used[deck] or p in new: continue
        new.add(p)
    for p in sorted(new):
        e, g = int(p[1:4]), int(p[6:8])
        k = copy.deepcopy(tmpl[deck])
        k['seed'] = 8200000 + e + 1; k['game_index'] = e
        k['duel']['seed'] = 8100000 + g + 1; k['duel']['game_index'] = g
        k['name'] = f'RDW__{deck}__{p}n'
        jobs.append((deck, p + 'n', k))
out = []
for deck, pair, j in jobs:
    for tag, extra in (('C', {'develop_alt': 'off'}), ('A', {'develop_alt': 'on'}),
                       ('AF', {'develop_alt': 'on', 'a_land_free_first': 'on'})):
        k = copy.deepcopy(j)
        k['name'] = f'{tag}__{deck}__{pair}'
        k['duel'].update(extra)
        k['duel'].pop('log', None)
        out.append(k)
json.dump({'jobs': out}, open(dst, 'w'), indent=0)
print(len(out), collections.Counter(x['name'].split('__')[0] for x in out))
