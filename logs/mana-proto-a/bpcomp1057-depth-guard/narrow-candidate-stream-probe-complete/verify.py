#!/usr/bin/env python3
"""Verify the candidate-stream comparison receipts and decision controls."""

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def rows(group):
    result = {}
    for path in (ROOT / group / 'wins').glob('*.wins'):
        seed, turn, digest = path.read_text().split()
        unit_seed, units = path.with_suffix('.units').read_text().split()
        assert seed == unit_seed
        result[path.stem.split('__', 1)[1]] = (int(turn), digest, int(units))
    return result


def one(group, prefix):
    found = [(key, value) for key, value in rows(group).items() if key.startswith(prefix)]
    assert len(found) == 1, (group, prefix)
    return found[0][1]


def main():
    source_prefixes = {
        'admission': '68caf1240', 'cadence': 'bc02f63af',
        'burst': 'daf37dcdf', 'combo': 'daf37dcdf', 'gains': 'daf37dcdf',
        'early_cap': '5fbc8014e', 'turnscope': '1694b39a9',
        'depth2_gains': '1694b39a9',
    }
    for group, prefix in source_prefixes.items():
        meta = json.loads((ROOT / group / 'meta.json').read_text())
        assert meta['source_commit'].startswith(prefix), group
        assert meta['status'] == 'ENGINE_COMPLETE', group
        assert all(value == 0 for key, value in meta.items() if key.endswith('_exit')), group
    for group in ('admission/cadence0', 'cadence/cadence0', 'burst/cadence0burst1'):
        assert len(rows(group)) == 7
        for deck, turn, digest, units in (
            ('Hydras', 7, '5caf0d1c9843aa2f', 77389),
            ('StorageLands_alpha_bloom_c27', 6, '699575d473fd57ca', 53978),
            ('StorageLands_alpha_bloom_c47', 6, 'cbf48f3bec04f8a2', 32090),
            ('BloodSun', 7, '22041ec1452e1bdb', 75426),
            ('Goblins', 4, '123984371a199488', 109782),
            ('EldraziDisplacerFlicker', 3, '95cce60d132babd5', 650),
            ('Elves', 3, 'eeb1f059eee06ee1', 521)):
            assert one(group, deck) == (turn, digest, units), (group, deck)
    for group in ('burst/cadence3burst16', 'burst/cadence10burst64'):
        assert one(group, 'Hydras')[:2] == (6, '912008e578e5db59')
        assert all(one(group, prefix)[0] == 6 for prefix in
                   ('StorageLands_alpha_bloom_c27', 'StorageLands_alpha_bloom_c47'))
        assert one(group, 'BloodSun')[0] == 7
        assert one(group, 'Goblins')[0] == 4
    for group in ('combo/cad3b16depth2', 'combo/cad10b64depth2'):
        assert one(group, 'Hydras')[0] == 6
        assert one(group, 'Goblins')[:2] == (3, '34b1c87e556b9bf2')
        assert all(one(group, prefix)[0] == 6 for prefix in
                   ('StorageLands_alpha_bloom_c27', 'StorageLands_alpha_bloom_c47'))
        assert one(group, 'BloodSun')[0] == 7
    for group in ('early_cap/cap1reserve10', 'early_cap/cap3reserve10',
                  'early_cap/cap5reserve10', 'early_cap/cap10reserve10'):
        assert one(group, 'BloodSun')[:2] == (6, '42fd91ddb226de5c')
        assert all(one(group, prefix)[0] == 7 for prefix in
                   ('StorageLands_alpha_bloom_c27', 'StorageLands_alpha_bloom_c47'))
    assert one('turnscope/maxturn1', 'StorageLands_alpha_bloom_c27')[0] == 6
    assert one('turnscope/maxturn1', 'StorageLands_alpha_bloom_c47')[0] == 7
    assert one('turnscope/maxturn1', 'BloodSun')[0] == 7
    for group, arms, expected_units in (
        ('gains', ('cadence0', 'cadence3burst16', 'cadence10burst64'),
         (283254, 286376, 286396)),
        ('depth2_gains', ('baseline', 'candidate'), (283254, 320312))):
        all_rows = [rows(f'{group}/{arm}') for arm in arms]
        assert all(len(x) == 34 for x in all_rows)
        assert all(set(x) == set(all_rows[0]) for x in all_rows)
        assert all(all(x[key][:2] == all_rows[0][key][:2] for key in x)
                   for x in all_rows[1:])
        assert tuple(sum(value[2] for value in x.values()) for x in all_rows) == expected_units
    assert one('bloodsun_trace/reserve_only', 'BloodSun')[0] == 6
    assert one('bloodsun_trace/cadence_uncapped', 'BloodSun')[0] == 7
    assert one('bloodsun_trace/cadence_cap1', 'BloodSun')[0] == 6
    print('verified: flag-off digests, focused witnesses, 34 gains and Blood Sun trace arms')


if __name__ == '__main__':
    main()
