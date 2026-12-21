#!/usr/bin/env python3
"""Score the native same-plan haste prototype screen (run-hasteseq.py) against each block's archived original (A off),
next to S10 / S10P. Every deck on 1542000; Elves and Fungus on all seven S10 blocks. CPU per deck vs S10P's old arm of
1542000 (a different batch on the same saturated 32-worker box: approximate). Run with CLEAN_ORIG as for S10/S10P."""

import gzip
import importlib.util
import json
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
RUN = SCRATCH / 'hasteseq'
spec = importlib.util.spec_from_file_location('cpv2', HERE / 'check-pooled-v2.py')
cpv2 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cpv2)


def sc(t):
    return t if t > 0 else 9


def deck_of(rest):
    return rest.rsplit('_alpha_bloom_c', 1)[0]


def main():
    meta = json.loads((RUN / 'meta.json').read_text())
    assert meta.get('engine_exit') == 0
    assert '=== BATCH done (8100 jobs, 81000 games) ===' in (RUN / 'batch.out').read_text()
    hs = defaultdict(lambda: defaultdict(dict))
    for wins in sorted((RUN / 'wins').glob('k*__hs__*.wins')):
        block, _, rest = wins.name[:-5].split('__', 2)
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            hs[block[1:]][deck_of(rest)][seed] = (int(wt), digest)
    refs = cpv2.references()
    s10 = json.load(gzip.open(HERE / 's10_p100_pooled/all-games.json.gz', 'rt'))['trial']
    s10p = json.load(gzip.open(HERE / 's10p_p100_pooled/all-games.json.gz', 'rt'))['trial']
    cpu_hs, cpu_old = defaultdict(int), defaultdict(int)
    for line in (RUN / 'batch.out').read_text().splitlines():
        if ': played=' in line and line.startswith('k1542000__'):
            cpu_hs[deck_of(line.split(':', 1)[0].split('__', 2)[2])] += int(line.rsplit('cpu=', 1)[1].split()[0])
    for line in (SCRATCH / 's10-priced-p100-pooled/batch.out').read_text().splitlines():
        if ': played=' in line and line.startswith('k1542000__old__'):
            cpu_old[deck_of(line.split(':', 1)[0].split('__', 2)[2])] += int(line.rsplit('cpu=', 1)[1].split()[0])
    per = {}
    for block, decks in hs.items():
        orig = refs[block][0]
        for deck, games in decks.items():
            r = per.setdefault(deck, {'net': 0, 'earlier': 0, 'later': 0, 'digest_diff': 0, 'games': 0,
                                      's10': 0, 's10p': 0, 'later_games': [], 'blocks': set()})
            r['blocks'].add(block)
            for seed, (wt, dg) in games.items():
                o = orig[deck][seed]
                d = sc(wt) - sc(o['wt'])
                r['net'] += d
                r['earlier'] += d < 0
                r['later'] += d > 0
                r['digest_diff'] += dg != o['digest']
                r['games'] += 1
                r['s10'] += sc(s10[block][deck][seed]['wt']) - sc(o['wt'])
                r['s10p'] += sc(s10p[block][deck][seed]['wt']) - sc(o['wt'])
                if d > 0:
                    r['later_games'].append((block, seed, o['wt'], wt))
    for deck, r in per.items():
        r['blocks'] = sorted(r['blocks'])
        r['cpu_pct_1542000_vs_s10p_old'] = round(100 * (cpu_hs[deck] / cpu_old[deck] - 1), 1) if cpu_old[deck] else None
    moved = {d: r for d, r in per.items() if r['digest_diff']}
    dest = HERE / 'hasteseq'
    dest.mkdir(exist_ok=True)
    tot_cpu = round(100 * (sum(cpu_hs.values()) / sum(cpu_old[d] for d in cpu_hs) - 1), 1)
    (dest / 'result.json').write_text(json.dumps({'per_deck': per, 'cpu_pct_all_1542000': tot_cpu, 'meta': meta},
                                                 indent=2) + '\n')
    lines = ['# Native same-plan haste prototype (A off) vs original; decks whose digests moved', '',
             '| Deck | blocks | games | digest diffs | net (earlier/later) | S10 net | S10P net | CPU vs old (1542000, approx) |',
             '|---|---:|---:|---:|---:|---:|---:|---:|']
    for d in sorted(moved, key=lambda d: per[d]['net']):
        r = per[d]
        lines.append(f"| {d} | {len(r['blocks'])} | {r['games']} | {r['digest_diff']} | {r['net']:+d} "
                     f"({r['earlier']}/{r['later']}) | {r['s10']:+d} | {r['s10p']:+d} | {r['cpu_pct_1542000_vs_s10p_old']:+.1f}% |")
    lines += ['', f'Decks unmoved (digest-identical to the original): {len(per) - len(moved)} of {len(per)}',
              f'All-deck CPU on 1542000 vs S10P old arm (different batch, approx): {tot_cpu:+.1f}%',
              'Later games: ' + json.dumps({d: r['later_games'] for d, r in moved.items() if r['later_games']})]
    (dest / 'table.md').write_text('\n'.join(lines) + '\n')
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
