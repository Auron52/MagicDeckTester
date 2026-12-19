#!/usr/bin/env python3
"""Identity arm check (MTG_AUG_ALLOWANCE_PCT=0, MTG_AUG_SPLIT_PLAYOUT=1, mtg.inner4): every trial__ game of block 1542000
must equal the original arm digest for digest. Reference: the archived original arm of the same block
(../bp-wave-balanced-positive-fresh1542000-complete/all-games.json.gz, binary tree b686d64). A difference is either a
leak of A into the game or drift of the original arm across binaries; the rollouts-split screen re-runs the original arm
of 1542000 on inner3, which separates the two. argv[1]: destination directory (default identity_pct0)."""

import gzip
import json
import os
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
RUN = Path(os.environ.get('CHECK_OUT', '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/pct0-identity'))
REF = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete/all-games.json.gz'
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def main():
    dest = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / 'identity_pct0'
    meta = json.loads((RUN / 'meta.json').read_text())
    assert meta.get('engine_exit') == 0, meta.get('status')
    ref = json.loads(gzip.decompress(REF.read_bytes()))
    games = defaultdict(dict)
    for wins in sorted((RUN / 'wins').glob('k1542000__trial__*.wins')):
        name = wins.name[:-5]
        deck = name.rsplit('__', 1)[1].rsplit('_alpha_bloom_c', 1)[0]
        units = dict(l.split() for l in (RUN / 'wins' / (name + '.units')).read_text().splitlines())
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            games[deck][seed] = {'wt': int(wt), 'digest': digest, 'units': int(units[seed])}
    n = sum(len(v) for v in games.values())
    assert n == 69000, n
    diff, wt_diff, units_diff = [], Counter(), Counter()
    units_old = units_new = 0
    for deck, seeds in sorted(games.items()):
        for seed, g in seeds.items():
            o = ref[deck]['old'][seed]
            units_old += o['units']; units_new += g['units']
            if g['units'] != o['units']:
                units_diff[deck] += 1
            if g['digest'] != o['digest'] or g['wt'] != o['wt']:
                diff.append({'deck': deck, 'seed': int(seed), 'old_wt': o['wt'], 'new_wt': g['wt'],
                             'old_digest': o['digest'], 'new_digest': g['digest']})
                if g['wt'] != o['wt']:
                    wt_diff[deck] += 1
    cpu = Counter()
    for line in (RUN / 'batch.out').read_text().splitlines():
        m = ROW.match(line)
        if m:
            cpu['games'] += int(m.group(2)); cpu['cpu_ms'] += int(m.group(4))
    result = {'games': n, 'digest_or_wt_differences': len(diff), 'win_turn_differences': sum(wt_diff.values()),
              'win_turn_differences_by_deck': dict(wt_diff), 'units_differences_by_deck': dict(units_diff),
              'units_old': units_old, 'units_identity': units_new, 'cpu_ms_identity': cpu['cpu_ms'],
              'differences': sorted(diff, key=lambda d: (d['deck'], d['seed'])), 'meta': meta}
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'result.json').write_text(json.dumps(result, indent=1) + '\n')
    print(f'identity arm: {n} games; digest/win-turn differences {len(diff)}; win-turn differences {sum(wt_diff.values())} '
          f'{dict(wt_diff)}; games with different units {sum(units_diff.values())}; units old {units_old} identity '
          f'{units_new} ({100 * (units_new - units_old) / units_old:+.3f}%)')
    for d in result['differences'][:40]:
        print(' ', d)


if __name__ == '__main__':
    main()
