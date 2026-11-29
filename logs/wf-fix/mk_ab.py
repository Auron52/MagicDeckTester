#!/usr/bin/env python3
# mk_ab.py (wf-fix, 2026-11-28; from logs/ds-apply4/mk_ab.py): held-out paired PLAY-SETTING A/B of the wf-fix levers,
# all off vs all on (plus optional leave-one-out arms on chosen decks), ONE pooled `mtg --batch` manifest.
#   usage: python3 logs/wf-fix/mk_ab.py <out.json> [--base N] [--n N] [--wf N] [--hg N] [--decks k1,...] [--loo k1,...]
# Paired: game gi -> seed BASE + gi, game_index gi on every arm. Depth AND budget omitted (each deck's play block).
import json, os, re, argparse
ap = argparse.ArgumentParser()
ap.add_argument('out')
ap.add_argument('--base', type=int, default=34000000)
ap.add_argument('--n', type=int, default=300, help='games per arm, every deck but Worldfire')
ap.add_argument('--wf', type=int, default=2000, help='games per arm, Worldfire standard')
ap.add_argument('--wfhg', type=int, default=1000, help='games per arm, Worldfire 2HG')
ap.add_argument('--decks', default='')
ap.add_argument('--big', default='', help='decks with --nbig games')
ap.add_argument('--nbig', type=int, default=400)
ap.add_argument('--loo', default='', help='decks that also get the leave-one-out arms')
ap.add_argument('--chunk', type=int, default=25)
o = ap.parse_args()
L = ['MTG_LINE_KEEP_SEQ_WALK', 'MTG_CONT_LINE_KEEP', 'MTG_CONT_LINE_SEQ', 'MTG_LINE_SEQ_ORDER', 'MTG_LINE_SEQ_KEEP_MAKER']
SHORT = {'MTG_LINE_KEEP_SEQ_WALK': 'nowalk', 'MTG_CONT_LINE_KEEP': 'nockeep', 'MTG_CONT_LINE_SEQ': 'nocseq',
         'MTG_LINE_SEQ_ORDER': 'noorder', 'MTG_LINE_SEQ_KEEP_MAKER': 'nomaker'}
ARMS = {'off': {k: False for k in L}, 'on': {k: True for k in L}}
LOO = {SHORT[x]: {k: (k != x) for k in L} for x in L}
HG = {"starting_life": 30, "opponent_heads": 2}
src = open('test/regression_cases.sh').read()
def amap(name):
    m = re.search(r'^declare -A %s=\((.*?)^\)' % name, src, re.S | re.M)
    out = {}
    for line in m.group(1).splitlines():
        mm = re.match(r'\s+\[(\w+)\]=(".*?"|\S+)', line)
        if mm:
            out[mm.group(1)] = mm.group(2).strip('"')
    return out
F, P = amap('DECK_FILE'), amap('DECK_PROF')
decks = [d for d in o.decks.split(',') if d]
big = set(d for d in o.big.split(',') if d)
loo = set(d for d in o.loo.split(',') if d)
shapes = []
for k in decks:
    assert k in F and os.path.exists(F[k]) and os.path.exists(P[k]), k
    n = o.wf if k == 'worldfire' else (o.nbig if k in big else o.n)
    shapes.append((k + 'play', k, n, False))
    if k == 'worldfire' and o.wfhg > 0:
        shapes.append((k + '2hgplay', k, o.wfhg, True))
jobs = []
for (tag, k, n, hg) in shapes:
    arms = dict(ARMS)
    if k in loo:
        arms.update(LOO)
    for off in range(0, n, o.chunk):
        for arm, fl in arms.items():
            j = {"name": f"{arm}__{tag}__o{off}", "deck": F[k], "profile": P[k], "games": min(o.chunk, n - off),
                 "seed": o.base + off, "game_index": off, "flags": dict(fl)}
            if hg:
                j.update(HG)
            jobs.append(j)
json.dump({"jobs": jobs}, open(o.out, 'w'), indent=0)
print(len(shapes), 'shapes', len(jobs), 'jobs', sum(j['games'] for j in jobs), 'games', '(base %d)' % o.base)
