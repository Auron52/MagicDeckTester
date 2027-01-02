#!/usr/bin/env python3
"""idea-mburn items A and B: write the replay manifests (no games are run here).

usage: python3 logs/duel/idea-mburn/mk_repros.py [<out_dir>]   (default build/scratch/idea-mburn/rep)

Writes <out_dir>/A/manifest.json (the three window repros) and <out_dir>/B/manifest.json (the two main-2 plateau repros),
each job copied from the set11 manifest with "stop_after_round" set. Each item runs as TWO batches that differ only in
the item's env flag (it is env-only, not a heurarm slot), e.g. for A:

  B=<combined binary>; T=<combined tree>; R=build/scratch/idea-mburn/rep/A
  bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env -C $T env MTG_PGO=0 MTG_FOV_DUMP=1 \
      $B --batch $R/manifest.json --threads 2 --cards-json build/scratch/duel/set11/cards.json \
      --game-log-dir $R/off/logs --game-trace-dir $R/off/trace > $R/off/batch.out 2> $R/off/batch.err
  (same with MTG_DUEL_WINDOW_OWN_TURN_FULL=1 and $R/on/...)

Item B's "on" arm sets MTG_SWL_NOWIN_LAND_KEEP=1; its main-2 search rows are in each step's `why` in the duel trace.
"""
import json
import os
import sys

ROOT = '/workspaces/MagicDeckTester'
SRC = ROOT + '/build/scratch/duel/set11/manifest.full.json'
out = sys.argv[1] if len(sys.argv) > 1 else ROOT + '/build/scratch/idea-mburn/rep'

ITEMS = {
    # item A: the window's own-turn price (MTG_DUEL_WINDOW_OWN_TURN_FULL)
    'A': [('S11__MBurn__Stompy__00', 3),    # seq 39: A's r3 end-step Fireblast on 2 Mountains -> Elvish Archdruid
          ('S11__Cyclone__MBurn__01', 5),   # seq 62: B's r5 after-blockers Searing Blaze 1+1 -> face + Curator
          ('S11__Merfolk__MBurn__01', 5)],  # seq 60: B's r5 end-step Fiery Islet sacrifice (2 lands, Chandra x2)
    # item B: the no-win land-keep order (MTG_SWL_NOWIN_LAND_KEEP)
    'B': [('S11__MBurn__Stompy__01', 3),    # seq 24-25: A's T3 main 2 Fireblast (2 Mountains) + Incinerator, v=2200
          ('S11__Stompy__MBurn__01', 3)],   # seq 40-41: B's T3 main 2, the same line
}

src = json.load(open(SRC))
jobs = {j['name']: j for j in src['jobs']}
for item, picks in ITEMS.items():
    sel = []
    for name, stop in picks:
        j = json.loads(json.dumps(jobs[name]))
        j['duel']['stop_after_round'] = stop
        sel.append(j)
    d = os.path.join(out, item)
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, 'manifest.json'), 'w') as fh:
        json.dump({'jobs': sel}, fh, indent=1)
    print(f'{item}: {len(sel)} jobs -> {d}/manifest.json')
