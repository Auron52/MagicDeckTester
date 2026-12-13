"""Interim read of fresh1017 while the resume runs: paired changes for decks whose every job is complete."""
from pathlib import Path
import collections, json, sys
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
d = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/fresh1017')
sys.path.insert(0, str(root / 'scripts'))
import mana_inplay as mi
jobs = json.loads((d / 'manifest.json').read_text())['jobs']
stats, rows = mi.read_results(str(d))
by = collections.defaultdict(set)
for (jn, gi) in stats: by[jn].add(gi)
done = {j['name'] for j in jobs if by[j['name']] == set(range(j['game_index'], j['game_index'] + j['games']))
        and int(rows.get(j['name'], {}).get('played', 0)) == j['games']}
deckjobs = collections.defaultdict(list)
for j in jobs: deckjobs[j['name'].split('__', 1)[1].rsplit('_fresh_c', 1)[0]].append(j)
score = lambda w: w if w > 0 else 9
out = {}
for deck, js in sorted(deckjobs.items()):
    if not all(j['name'] in done for j in js): continue
    g = {'old': {}, 'trial': {}}; cpu = {'old': 0, 'trial': 0}
    for j in js:
        arm = j['name'].split('__')[0]
        for gi in range(j['game_index'], j['game_index'] + j['games']):
            f = stats[(j['name'], gi)]; g[arm][gi] = int(f['wt']); cpu[arm] += int(f['game_ns'])
    ch = [(gi, g['old'][gi], g['trial'][gi]) for gi in sorted(g['old']) if g['old'][gi] != g['trial'][gi]]
    c = collections.Counter('lost' if n <= 0 < o else 'recovered' if o <= 0 < n else 'earlier' if n < o else 'later' for _, o, n in ch)
    out[deck] = dict(old=sum(map(score, g['old'].values())) / len(g['old']), new=sum(map(score, g['trial'].values())) / len(g['trial']),
                     counts=dict(c), cpu_ratio=cpu['trial'] / cpu['old'], worse=[x for x in ch if score(x[2]) > score(x[1])])
tot = collections.Counter()
for r in out.values(): tot.update(r['counts'])
print('complete decks', len(out), 'of', len(deckjobs), dict(tot))
for k, r in out.items():
    if r['counts'] or r['cpu_ratio'] > 1.15:
        print(f"{k:28s} {r['old']:.4f} {r['new']:.4f} {r['counts']} cpu {r['cpu_ratio']:.3f} worse {r['worse']}")
json.dump(out, open(d / 'interim.json', 'w'), indent=1)
