#!/usr/bin/env python3
"""Reconcile the two complete worse decks and their d8 receipts before the full batch ends."""

import hashlib
import json
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FULL = S8 / 'bpcomp1057dg-full-shipped-1533000'
RECOVER = BASE / 'full-shipped-1533000-recover'
DEST = RECOVER / 'interim-complete-decks'
MANIFEST_SHA = '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
DECKS = ('AccomplishedAlchemist', 'JumboCactuar')
AA_POOL_SEEDS = (1533153, 1533463, 1533526, 1533538, 1533689, 1533838)
EXPECTED_LATER = {('AccomplishedAlchemist', seed) for seed in (*AA_POOL_SEEDS, 1533165)}
EXPECTED_LATER.add(('JumboCactuar', 1533316))


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def receipt(path):
    data = json.loads((path / 'receipt.json').read_text())
    files = {str(p.relative_to(path)) for p in path.rglob('*')
             if p.is_file() and p.name != 'receipt.json'}
    assert set(data) == files, path
    assert all(sha256(path / name) == digest for name, digest in data.items()), path
    return len(data), sha256(path / 'receipt.json')


def complete_deck(deck):
    out = {}
    for arm in ('old', 'trial'):
        rows = {}
        for chunk in range(100):
            stem = f'{arm}__{deck}_fresh_c{chunk}'
            wins = (FULL / 'wins' / (stem + '.wins')).read_text().splitlines()
            units = (FULL / 'wins' / (stem + '.units')).read_text().splitlines()
            assert len(wins) == len(units) == 10, stem
            w = {}
            u = {}
            for line in wins:
                seed, wt, digest = line.split()
                seed = int(seed)
                assert seed not in w and len(digest) == 16
                w[seed] = {'wt': int(wt), 'digest': digest}
            for line in units:
                seed, value = line.split()
                seed = int(seed)
                assert seed not in u
                u[seed] = int(value)
            expected = set(range(1533000 + chunk * 10, 1533010 + chunk * 10))
            assert set(w) == set(u) == expected, stem
            for seed in expected:
                assert seed not in rows
                rows[seed] = {**w[seed], 'units': u[seed]}
        assert set(rows) == set(range(1533000, 1534000))
        out[arm] = rows
    return out


def main():
    assert not DEST.exists()
    assert sha256(FULL / 'manifest.json') == MANIFEST_SHA
    meta = json.loads((FULL / 'meta.json').read_text())
    assert meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['seed_base'] == 1533000 and meta['games_per_arm'] == 1000
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                           'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['budget_overrides'] == {}
    rows = {deck: complete_deck(deck) for deck in DECKS}
    score = lambda wt: wt if wt > 0 else 9
    deck_sums = {}
    later = set()
    for deck in DECKS:
        old, trial = rows[deck]['old'], rows[deck]['trial']
        deck_sums[deck] = sum(score(trial[seed]['wt']) - score(old[seed]['wt'])
                              for seed in old)
        later.update((deck, seed) for seed in old
                     if score(trial[seed]['wt']) > score(old[seed]['wt']))
    assert deck_sums == {deck: 1 for deck in DECKS}
    assert later == EXPECTED_LATER, later
    archives = {}
    for deck, seed in (('JumboCactuar', 1533316), ('AccomplishedAlchemist', 1533165)):
        path = RECOVER / f'{deck}-{seed}'
        archives[path.name] = receipt(path)
    pool_path = RECOVER / 'AccomplishedAlchemist-pool6'
    archives[pool_path.name] = receipt(pool_path)
    pool = json.loads((pool_path / 'result.json').read_text())
    assert pool['status'] == 'COMPLETE' and pool['engine_exit'] == 0
    assert pool['population'] == 'full-shipped-1533000'
    assert pool['full_manifest_sha256'] == MANIFEST_SHA
    assert set(pool['games']) == {str(seed) for seed in AA_POOL_SEEDS}
    recoveries = []
    for deck, seed in sorted(later):
        result = (pool['games'][str(seed)] if deck == 'AccomplishedAlchemist'
                  and seed in AA_POOL_SEEDS else
                  json.loads((RECOVER / f'{deck}-{seed}' / 'result.json').read_text()))
        play = {arm: rows[deck][arm][seed] for arm in ('old', 'trial')}
        assert result['target'] == f'{deck}:{seed}' and result['play'] == play
        assert result['engine_exit'] == 0 and result['fd_lines'] == []
        assert result['recovered'] is True
        wt = result['d8_replay']['wt']
        assert 0 < wt <= play['old']['wt']
        recoveries.append({'deck': deck, 'seed': seed, 'original_play_turn': play['old']['wt'],
                           'A_play_turn': play['trial']['wt'], 'A_depth8_turn': wt,
                           'A_depth8_digest': result['d8_replay']['digest'],
                           'A_depth8_units': result['d8_replay']['units']})
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists()
    stage.mkdir(parents=True)
    result = {'status': 'COMPLETE', 'scope': 'two complete fifth-population decks only',
              'full_manifest_sha256': MANIFEST_SHA, 'deck_summed_turn_deltas': deck_sums,
              'paired_seeds_per_deck': 1000, 'later_count': len(later),
              'recovered_count': len(recoveries), 'recovered': recoveries,
              'archive_receipts': {name: {'files': count, 'sha256': digest}
                                   for name, (count, digest) in archives.items()}}
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Fifth population: interim complete-deck recovery check', '',
             'This check covers all 1,000 paired seeds for Accomplished Alchemist',
             'and Jumbo Cactuar while the 69-deck batch continues. Both decks',
             'are +1 summed turn under A at shipped settings. Every one of their',
             'eight A-later games has an exact-candidate depth-8/unlimited replay',
             'with engine exit 0, no forecast divergence and a win by the original',
             'play turn. All three archive receipts were rehashed.', '',
             '| Deck | Seed | Original play | A play | A depth 8 |',
             '|---|---:|---:|---:|---:|']
    lines += [f'| {row["deck"]} | {row["seed"]} | {row["original_play_turn"]} | '
              f'{row["A_play_turn"]} | {row["A_depth8_turn"]} |' for row in recoveries]
    lines += ['', 'This closes recovery for these two complete decks only. The other',
              '67 decks and the final all-deck checker remain pending. The +1',
              'per-deck quality deficits still fail the adoption rule.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(p.relative_to(stage)): sha256(p)
                                                   for p in sorted(stage.rglob('*')) if p.is_file()},
                                                  indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'decks': deck_sums,
                      'later': len(later), 'recovered': len(recoveries)}))


if __name__ == '__main__':
    main()
