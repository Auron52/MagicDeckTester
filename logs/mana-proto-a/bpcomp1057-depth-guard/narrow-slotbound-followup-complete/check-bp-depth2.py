#!/usr/bin/env python3
"""Score the MTG_BP_DEPTH=2 native screen (run-bp-depth2.py) against each block's archived original (A off, depth 1).
Every deck on 1542000; AA on all seven S10 blocks. Units vs the original's per-game units where archived; CPU per deck
on 1542000 vs S10P's old arm (different batch on the same saturated 32-worker box: approximate). Run with CLEAN_ORIG."""

import gzip
import importlib.util
import json
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
RUN = SCRATCH / 'bp-depth2'
spec = importlib.util.spec_from_file_location('cpv2', HERE / 'check-pooled-v2.py')
cpv2 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cpv2)


def sc(t):
    return t if t > 0 else 9


def deck_of(rest):
    return rest.rsplit('_alpha_bloom_c', 1)[0]


def main():
    meta = json.loads((RUN / 'meta.json').read_text())
    assert meta.get('engine_exit') == 0, meta.get('status')
    assert '=== BATCH done (7500 jobs, 75000 games) ===' in (RUN / 'batch.out').read_text()
    rows = defaultdict(lambda: defaultdict(dict))
    for wins in sorted((RUN / 'wins').glob('k*__bp2__*.wins')):
        name = wins.name[:-5]
        block, _, rest = name.split('__', 2)
        units = dict(l.split() for l in (RUN / 'wins' / (name + '.units')).read_text().splitlines())
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            rows[block[1:]][deck_of(rest)][seed] = (int(wt), digest, int(units[seed]))
    refs = cpv2.references()
    s10 = json.load(gzip.open(HERE / 's10_p100_pooled/all-games.json.gz', 'rt'))['trial']
    s10p = json.load(gzip.open(HERE / 's10p_p100_pooled/all-games.json.gz', 'rt'))['trial']
    cpu_new, cpu_old = defaultdict(int), defaultdict(int)
    for line in (RUN / 'batch.out').read_text().splitlines():
        if ': played=' in line and line.startswith('k1542000__'):
            cpu_new[deck_of(line.split(':', 1)[0].split('__', 2)[2])] += int(line.rsplit('cpu=', 1)[1].split()[0])
    for line in (SCRATCH / 's10-priced-p100-pooled/batch.out').read_text().splitlines():
        if ': played=' in line and line.startswith('k1542000__old__'):
            cpu_old[deck_of(line.split(':', 1)[0].split('__', 2)[2])] += int(line.rsplit('cpu=', 1)[1].split()[0])
    per = {}
    for block, decks in rows.items():
        orig = refs[block][0]
        for deck, games in decks.items():
            r = per.setdefault(deck, {'net': 0, 'earlier': 0, 'later': 0, 'digest_diff': 0, 'games': 0, 'u_new': 0,
                                      'u_old': 0, 's10': 0, 's10p': 0, 'later_games': [], 'earlier_games': [],
                                      'blocks': []})
            r['blocks'].append(block)
            for seed, (wt, dg, u) in games.items():
                o = orig[deck][seed]
                d = sc(wt) - sc(o['wt'])
                r['net'] += d
                r['games'] += 1
                r['digest_diff'] += dg != o['digest']
                if d > 0:
                    r['later'] += 1
                    r['later_games'].append([block, int(seed), o['wt'], wt])
                elif d < 0:
                    r['earlier'] += 1
                    r['earlier_games'].append([block, int(seed), o['wt'], wt])
                if 'units' in o:
                    r['u_new'] += u
                    r['u_old'] += o['units']
                for tag, src in (('s10', s10), ('s10p', s10p)):
                    t = src.get(block, {}).get(deck, {}).get(seed)
                    if t is not None:
                        r[tag] += sc(t['wt'] if isinstance(t, dict) else t[0]) - sc(o['wt'])
    out = []
    moved = {d: r for d, r in per.items() if r['digest_diff'] or d == 'AccomplishedAlchemist'}
    out.append(f"BP_DEPTH=2 native screen: {len(per)} decks; {sum(r['games'] for r in per.values())} games; "
               f"{sum(1 for r in per.values() if r['digest_diff'])} decks with any digest change")
    out.append(f"{'deck':28s} {'games':>6s} {'net':>5s} {'earl':>5s} {'later':>5s} {'dg':>5s} {'units%':>7s} "
               f"{'cpu1542%':>8s} {'S10':>5s} {'S10P':>5s}")
    for d, r in sorted(moved.items(), key=lambda kv: kv[1]['net']):
        up = 100.0 * (r['u_new'] / r['u_old'] - 1) if r['u_old'] else float('nan')
        cp = 100.0 * (cpu_new[d] / cpu_old[d] - 1) if cpu_old.get(d) else float('nan')
        out.append(f"{d:28s} {r['games']:6d} {r['net']:+5d} {r['earlier']:5d} {r['later']:5d} {r['digest_diff']:5d} "
                   f"{up:+7.1f} {cp:+8.1f} {r['s10']:+5d} {r['s10p']:+5d}")
    tot_new, tot_old = sum(cpu_new.values()), sum(cpu_old[d] for d in cpu_new)
    out.append(f"all decks on 1542000: net {sum(r['net'] for r in per.values()):+d}, CPU {100.0 * (tot_new / tot_old - 1):+.1f}% (approx)")
    for d, r in sorted(moved.items()):
        if r['later_games']:
            out.append(f"later {d}: {r['later_games']}")
    print('\n'.join(out))
    (HERE / 'bp_depth2').mkdir(exist_ok=True)
    (HERE / 'bp_depth2' / 'result.json').write_text(json.dumps({'per_deck': per, 'meta': meta}, indent=1, default=list) + '\n')
    (HERE / 'bp_depth2' / 'table.txt').write_text('\n'.join(out) + '\n')


if __name__ == '__main__':
    main()
