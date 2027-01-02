#!/usr/bin/env python3
"""Write the MTG_DUEL_CYC_OPT_CENSUS repro manifests (docs/design/duel-idea-cyclone.md section 6).

Usage: mk_census_repro.py <out_dir>
Reads build/scratch/duel/set11/manifest.full.json (read only; the set-11 jobs with their seeds, game indices, decks,
profiles, budgets and duel settings) and writes, under <out_dir>:
  cheap/manifest.json  -- jobs A and E (about 1.1k + 3.0k CPU-s in set 11): fits the small-job lane (--slots 2)
  heavy/manifest.json  -- jobs B, C and D (about 15k, 17k and 11k CPU-s in set 11): a big run, one at a time
Each job is copied verbatim except for duel.stop_after_round (the stop round below). The CPU figures are set 11's
game CPU through the stop round (worst_own.py); the int13k-f binary differs from set 11's, so games may diverge.
"""
import json
import os
import sys

SRC = '/workspaces/MagicDeckTester/build/scratch/duel/set11/manifest.full.json'
# (tag, job, stop round, why)
REPROS = [
    ('A', 'S11__EE__Cyclone__01', 2, 'Cyclone own search vs EE, r2 587 s (cheap); r1-r2 include EE forecasting Cyclone'),
    ('B', 'S11__Cyclone__EE__01', 4, 'Cyclone own search vs EE, r4 573 s of a 4,891 s half-turn; r1 seq 9 = the conserve case'),
    ('C', 'S10r__Cyclone__EE__00', 2, 'EE forecasting Cyclone, worst non-AB: r2 14,072 s dev (CF 13,817 s)'),
    ('D', 'AB__ctl__Stompy__Cyclone__01', 7, 'Cyclone own search vs Stompy, worst: r7 3,052 s (AB control arm = default env)'),
    ('E', 'S11__Stompy__Cyclone__00', 2, 'Cyclone vs Stompy cheap: Cyclone own r2 280 s + Stompy forecasting Cyclone r2 444 s'),
]
SETS = {'cheap': ['A', 'E'], 'heavy': ['B', 'C', 'D']}


def main():
    out = sys.argv[1]
    jobs = {j['name']: j for j in json.load(open(SRC))['jobs']}
    for name, tags in SETS.items():
        sel = []
        for tag, job, stop, why in REPROS:
            if tag not in tags:
                continue
            j = json.loads(json.dumps(jobs[job]))
            j['duel']['stop_after_round'] = stop
            sel.append(j)
            print(f'{name:5s} {tag} {job:30s} stop r{stop}: {why}')
        d = os.path.join(out, name)
        os.makedirs(os.path.join(d, 'logs'), exist_ok=True)
        os.makedirs(os.path.join(d, 'trace'), exist_ok=True)
        with open(os.path.join(d, 'manifest.json'), 'w') as f:
            json.dump({'jobs': sel}, f)


if __name__ == '__main__':
    main()
