#!/usr/bin/env python3
"""Score the native-at-more-budget control (run-native-budget.py): native d5 b30 / b40 on the six A-gain decks over the
seven S10 blocks, against each block's original (A off, d5 b20) from check-pooled-v2.references(), next to S10 and S10P
(trial arms of s10_p100_pooled / s10p_p100_pooled). Same-batch CPU: nb20 / nb30 / nb40 on 1542000. Identity: the explicit
nb20 arm must equal the original digest-for-digest. Run with CLEAN_ORIG=$L/clean-orig-1550-1551 (as for S10/S10P)."""

import gzip
import importlib.util
import json
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
RUN = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/native-budget')
spec = importlib.util.spec_from_file_location('cpv2', HERE / 'check-pooled-v2.py')
cpv2 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cpv2)

DECKS = ('AccomplishedAlchemist', 'EldraziDisplacerFlicker', 'Elves', 'Bruna', 'NivMizzetCombo', 'Beasts')
BLOCKS = ('1541000', '1542000', '1543000', '1544000', '1545000', '1550000', '1551000')


def sc(t):
    return t if t > 0 else 9


def main():
    dest = HERE / (sys.argv[1] if len(sys.argv) > 1 else 'native_budget')
    meta = json.loads((RUN / 'meta.json').read_text())
    assert meta.get('engine_exit') == 0
    assert '=== BATCH done (9000 jobs, 90000 games) ===' in (RUN / 'batch.out').read_text()
    rows = defaultdict(lambda: defaultdict(lambda: defaultdict(dict)))   # arm -> block -> deck -> seed -> (wt, digest)
    for wins in sorted((RUN / 'wins').glob('k*.wins')):
        block, arm, rest = wins.name[:-5].split('__', 2)
        deck = rest.rsplit('_alpha_bloom_c', 1)[0]
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            rows[arm][block[1:]][deck][seed] = (int(wt), digest)
    cpu = defaultdict(lambda: defaultdict(int))
    for line in (RUN / 'batch.out').read_text().splitlines():
        if ': played=' in line and line.startswith('k1542000__'):
            block, arm, rest = line.split(':', 1)[0].split('__', 2)
            cpu[arm][rest.rsplit('_alpha_bloom_c', 1)[0]] += int(line.rsplit('cpu=', 1)[1].split()[0])
    refs = cpv2.references()
    s10 = json.load(gzip.open(HERE / 's10_p100_pooled/all-games.json.gz', 'rt'))['trial']
    s10p = json.load(gzip.open(HERE / 's10p_p100_pooled/all-games.json.gz', 'rt'))['trial']
    # Identity of the explicit d5 b20 route.
    ident_diff = []
    orig42 = refs['1542000'][0]
    for deck in DECKS:
        for seed, (wt, dg) in rows['nb20']['1542000'][deck].items():
            if orig42[deck][seed]['digest'] != dg:
                ident_diff.append((deck, seed))
    table = {}
    for deck in DECKS:
        r = {}
        for arm in ('nb30', 'nb40', 'S10', 'S10P'):
            net = earlier = later = n = 0
            for b in BLOCKS:
                orig = refs[b][0][deck]
                for seed, o in orig.items():
                    if arm in ('nb30', 'nb40'):
                        t = rows[arm][b][deck][seed][0]
                    else:
                        t = (s10 if arm == 'S10' else s10p)[b][deck][seed]['wt']
                    d = sc(t) - sc(o['wt'])
                    net += d
                    earlier += d < 0
                    later += d > 0
                    n += 1
            r[arm] = {'net': net, 'earlier': earlier, 'later': later, 'games': n}
        base = cpu['nb20'][deck]
        r['cpu_pct_1542000'] = {a: round(100 * (cpu[a][deck] / base - 1), 1) for a in ('nb30', 'nb40')}
        table[deck] = r
    tot = {a: sum(table[d][a]['net'] for d in DECKS) for a in ('nb30', 'nb40', 'S10', 'S10P')}
    allcpu = {a: round(100 * (sum(cpu[a].values()) / sum(cpu['nb20'].values()) - 1), 1) for a in ('nb30', 'nb40')}
    dest.mkdir(exist_ok=True)
    out = {'identity_nb20_vs_original_1542000_diffs': ident_diff, 'per_deck': table, 'totals': tot,
           'cpu_pct_six_decks_1542000': allcpu, 'meta': meta}
    (dest / 'result.json').write_text(json.dumps(out, indent=2) + '\n')
    lines = ['# Native at more budget vs A (six A-gain decks, seven blocks, net turns vs original d5 b20)', '',
             '| Deck | nb30 net (earlier/later) | nb40 net (earlier/later) | S10 net | S10P net | CPU nb30 | CPU nb40 |',
             '|---|---:|---:|---:|---:|---:|---:|']
    for d in DECKS:
        t = table[d]
        lines.append(f"| {d} | {t['nb30']['net']:+d} ({t['nb30']['earlier']}/{t['nb30']['later']}) | "
                     f"{t['nb40']['net']:+d} ({t['nb40']['earlier']}/{t['nb40']['later']}) | {t['S10']['net']:+d} | "
                     f"{t['S10P']['net']:+d} | {t['cpu_pct_1542000']['nb30']:+.1f}% | {t['cpu_pct_1542000']['nb40']:+.1f}% |")
    lines += ['', f"Totals: {tot}", f"Six-deck CPU vs nb20 (1542000, same batch): {allcpu}",
              f"Identity (nb20 vs original 1542000): {len(ident_diff)} digests differ {ident_diff[:10]}"]
    (dest / 'table.md').write_text('\n'.join(lines) + '\n')
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
