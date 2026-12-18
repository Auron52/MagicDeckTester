#!/usr/bin/env python3
"""Pool per-deck A-minus-original summed win turns across held-out cohorts for the allowance build (USER 2026-12-17:
extra seeds are for variance in the averages)."""

import gzip
import json
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
PUBLISHED = HERE.parent / 'full-alpha-bloom-1541000-complete'


def score(turn):
    return turn if turn > 0 else 9


def cohorts(blocks):
    prior = json.load(gzip.open(PUBLISHED / 'all-games.json.gz', 'rt'))
    new = json.load(gzip.open(HERE / 'published_allowance_p50/all-games.json.gz', 'rt'))
    yield '1541000', {d: {s: (prior[d]['old'][s]['wt'], new[d][s]['wt']) for s in new[d]} for d in new}
    ref = json.load(gzip.open(HERE / 'fresh1543000_slim_sidecar/block/all-games.json.gz', 'rt'))
    new = json.load(gzip.open(HERE / 'fresh1543000_allowance_p50/all-games.json.gz', 'rt'))
    yield '1543000', {d: {s: (ref[d]['old'][s]['wt'], new[d][s]['wt']) for s in new[d]} for d in new}
    for first in blocks:
        archived = HERE / f'block{first}_allowance_p50/all-games.json.gz'
        rows = json.load(gzip.open(archived if archived.exists() else SCRATCH / f'allowance-p50-block{first}/all-games.json.gz', 'rt'))
        yield str(first), {d: {s: (rows[d]['old'][s]['wt'], rows[d]['trial'][s]['wt']) for s in rows[d]['old']}
                           for d in rows}


def main(blocks):
    net = defaultdict(dict)
    later = []
    for name, data in cohorts(blocks):
        for deck, games in data.items():
            total = 0
            for seed, (old, new) in games.items():
                shift = score(new) - score(old)
                total += shift
                if shift > 0:
                    later.append((name, deck, seed, old, new))
            net[deck][name] = total
    names = sorted({c for d in net.values() for c in d})
    lines = ['| Deck | ' + ' | '.join(names) + ' | Pooled |', '|---|' + '---:|' * (len(names) + 1)]
    worse = {}
    for deck in sorted(net):
        pooled = sum(net[deck].values())
        if any(net[deck].values()):
            lines.append(f'| {deck} | ' + ' | '.join(f'{net[deck].get(n, 0):+d}' for n in names) + f' | {pooled:+d} |')
        if pooled > 0:
            worse[deck] = pooled
    games = 1000 * len(names)
    lines.append('')
    lines.append(f'Decks with nonzero net shown; {len(net)} decks x {games} games pooled. Pooled worse decks: {worse or "none"}.')
    lines.append(f'A-later games ({len(later)}): ' + ', '.join(f'{d} {s} ({c}) T{o}->T{n}' for c, d, s, o, n in later))
    print('\n'.join(lines))
    return lines


if __name__ == '__main__':
    main([int(x) for x in sys.argv[1:]])
