#!/usr/bin/env python3
"""Verify the focused outcomes and 34-gain retention in this archive."""

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def rows(group):
    out = {}
    for path in (ROOT / group / 'wins').glob('*.wins'):
        key = path.stem.split('__', 1)[1]
        seed, turn, digest = path.read_text().split()
        unit_seed, units = path.with_suffix('.units').read_text().split()
        assert seed == unit_seed
        out[key] = (int(turn), digest, int(units))
    return out


def main():
    for group in ('focused', 'gains', 'combo'):
        meta = json.loads((ROOT / group / 'meta.json').read_text())
        assert meta['status'] == 'ENGINE_COMPLETE'
        assert all(value == 0 for key, value in meta.items() if key.endswith('_exit'))
        assert meta['source_commit'].startswith('af1898bea')
    baseline = rows('focused/tail0')
    tail3 = rows('focused/tail3')
    tail10 = rows('focused/tail10')
    assert len(baseline) == len(tail3) == len(tail10) == 7
    expected = {
        'Hydras': (7, 6, 6),
        'StorageLands_alpha_bloom_c27': (6, 6, 6),
        'StorageLands_alpha_bloom_c47': (6, 6, 6),
        'BloodSun': (7, 7, 7),
        'Goblins': (4, 4, 4),
        'EldraziDisplacerFlicker': (3, 3, 3),
        'Elves': (3, 3, 3),
    }
    for prefix, turns in expected.items():
        key = next(key for key in baseline if key.startswith(prefix))
        assert (baseline[key][0], tail3[key][0], tail10[key][0]) == turns, key
    assert tail3[next(k for k in baseline if k.startswith('Hydras'))][1] == '912008e578e5db59'
    gains = {arm: rows(f'gains/{arm}') for arm in ('tail0', 'tail3', 'tail10')}
    assert all(len(g) == 34 for g in gains.values())
    assert set(gains['tail0']) == set(gains['tail3']) == set(gains['tail10'])
    for key in gains['tail0']:
        for arm in ('tail3', 'tail10'):
            assert gains[arm][key][:2] == gains['tail0'][key][:2], (key, arm)
    assert {arm: sum(row[2] for row in gain.values()) for arm, gain in gains.items()} == {
        'tail0': 283254, 'tail3': 285448, 'tail10': 286210}
    combo = {arm: rows(f'combo/{arm}') for arm in
             ('tail3reserve10', 'tail3depth2', 'tail3reserve10depth2')}
    for gain in combo.values():
        assert set(gain) == set(baseline)
    for arm in ('tail3reserve10', 'tail3reserve10depth2'):
        assert all(combo[arm][key][0] == 7 for key in baseline if key.startswith('StorageLands'))
    for arm in ('tail3depth2', 'tail3reserve10depth2'):
        assert combo[arm][next(k for k in baseline if k.startswith('Goblins'))][0] == 3
        assert combo[arm][next(k for k in baseline if k.startswith('Hydras'))][0] == 7
    print('verified: seven focused controls, 34 retained gains, and three lever interactions')


if __name__ == '__main__':
    main()
