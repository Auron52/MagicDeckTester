#!/usr/bin/env python3
"""Validate and archive EDF 1534977 augmentation/composite source ablations."""

import hashlib
import json
import shutil
from pathlib import Path


BASE = Path(__file__).resolve().parent
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
DEST = BASE / 'edf1534977-ablation-complete'
SOURCES = {
    'fsw-turn2': S8 / 'edf1534977-fsw-turn2',
    'A-flag-ablation': S8 / 'edf1534977-A-flag-ablation',
    'bp-flag-ablation': S8 / 'edf1534977-bp-flag-ablation',
    'frozen-i137-d8': S8 / 'edf1534977-frozen-i137-d8',
}
FIXED_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
FROZEN_SHA = '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
A_DIGEST = '8a3ac248fdf21b83'
OLD_DIGEST = '69b7d8d4406565e5'
SEED = 1534977


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def row(folder, stem):
    win = (folder / 'wins' / (stem + '.wins')).read_text().split()
    unit = (folder / 'wins' / (stem + '.units')).read_text().split()
    assert len(win) == 3 and len(unit) == 2
    assert int(win[0]) == int(unit[0]) == SEED
    return {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}


def fd_lines(folder):
    return [line for line in (folder / 'batch.err').read_text().splitlines()
            if '[fd-diverge]' in line]


def main():
    assert not DEST.exists(), DEST
    trial = json.loads((BASE / 'full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977/result.json').read_text())
    old = json.loads((BASE / 'edf1534977-old-d8-control/result.json').read_text())
    assert trial['recovered'] is False and trial['engine_exit'] == 0
    assert (trial['d8_replay']['wt'], trial['d8_replay']['digest'], trial['d8_replay']['units']) == (
        4, A_DIGEST, 4751)
    assert (old['old_depth8']['wt'], old['old_depth8']['digest'], old['old_depth8']['units']) == (
        3, OLD_DIGEST, 2232)

    fsw = SOURCES['fsw-turn2']
    fsw_meta = json.loads((fsw / 'meta.json').read_text())
    assert fsw_meta['binary_sha256'] == FIXED_SHA
    assert fsw_meta['flags']['MTG_FSW_TURN'] == '2'
    assert fsw_meta['flags']['MTG_FSW_TRACE'] == '1'
    assert set(fsw_meta['runs']) == {'old', 'A'}
    fsw_rows = {}
    for arm, stem, expected in (
        ('old', f'old__EldraziDisplacerFlicker_{SEED}_d8b0', old['old_depth8']),
        ('A', f'trial__EldraziDisplacerFlicker_{SEED}_d8b0', trial['d8_replay']),
    ):
        folder = fsw / arm
        assert fsw_meta['runs'][arm]['exit'] == 0
        assert fsw_meta['runs'][arm]['fd_lines'] == 0
        assert fsw_meta['runs'][arm]['fsw_lines'] > 0
        assert fd_lines(folder) == []
        fsw_rows[arm] = row(folder, stem)
        assert fsw_rows[arm] == expected
    A_fsw = (fsw / 'A/batch.err').read_text()
    assert '[fsw]  T2' in A_fsw
    assert 'p=land=Adarkar Wastes;Cloud of Faeries,Emiel the Blessed,' in A_fsw

    A_dir = SOURCES['A-flag-ablation']
    A_meta = json.loads((A_dir / 'meta.json').read_text())
    assert A_meta['binary_sha256'] == FIXED_SHA and A_meta['exit'] == 0
    manifest = json.loads((A_dir / 'manifest.json').read_text())
    assert len(manifest['jobs']) == 8
    assert all(job['seed'] == job['game_index'] == SEED and job['depth'] == 8
               and job['budget_ms'] == 0 and job['games'] == 1
               and job['ignore_play_profile'] is True for job in manifest['jobs'])
    expected_off = {'mana_solver_augment_off', 'mana_plan_cert_off',
                    'mana_ideal_order_off', 'mana_native_tail_off',
                    'augment_nonbinding_bound_off', 'augment_no_plan_price_off',
                    'augment_lazy_cand_reset_off'}
    assert {job['name'] for job in manifest['jobs']} == {'full'} | expected_off
    A_rows = {job['name']: row(A_dir, job['name']) for job in manifest['jobs']}
    assert A_rows['full'] == trial['d8_replay']
    assert A_rows['mana_solver_augment_off'] == old['old_depth8']
    for name in expected_off - {'mana_solver_augment_off'}:
        assert A_rows[name]['wt'] == 4 and A_rows[name]['digest'] == A_DIGEST
    assert fd_lines(A_dir) == []

    bp = SOURCES['bp-flag-ablation']
    bp_meta = json.loads((bp / 'meta.json').read_text())
    assert bp_meta['binary_sha256'] == FIXED_SHA
    assert bp_meta['manifest_sha256'] == sha256(
        BASE / 'full-shipped-1534000-recover/EldraziDisplacerFlicker-1534977/manifest.json')
    assert set(bp_meta['runs']) == {'both_on', 'seq_off', 'guard_off', 'both_off'}
    bp_rows = {}
    for name, info in bp_meta['runs'].items():
        assert info['exit'] == 0 and info['fd_lines'] == 0
        assert fd_lines(bp / name) == []
        bp_rows[name] = row(bp / name, f'trial__EldraziDisplacerFlicker_{SEED}_d8b0')
        assert bp_rows[name] == trial['d8_replay']

    frozen = SOURCES['frozen-i137-d8']
    frozen_meta = json.loads((frozen / 'meta.json').read_text())
    assert frozen_meta['binary_sha256'] == FROZEN_SHA and frozen_meta['exit'] == 0
    assert frozen_meta['source_tree'] == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    assert frozen_meta['flags']['MTG_BP_DEV_SEQ_ALL'] == '0'
    assert frozen_meta['flags']['MTG_DVS_DEFER_DEPTH_GUARD'] == '0'
    assert fd_lines(frozen) == []
    frozen_row = row(frozen, f'trial__EldraziDisplacerFlicker_{SEED}_d8b0')
    assert frozen_row == trial['d8_replay']

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name, source in SOURCES.items():
        shutil.copytree(source, stage / name)
    result = {'seed': SEED, 'A_candidate_d8': trial['d8_replay'],
              'old_candidate_d8': old['old_depth8'], 'fsw_rows': fsw_rows,
              'A_flag_rows': A_rows, 'bp_flag_rows': bp_rows,
              'frozen_i137_A_d8': frozen_row,
              'A_off_recovers': True, 'composite_flags_do_not_change_row': True,
              'frozen_reproduces_A_gap': True}
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# EDF 1534977: augmentation and breakpoint ablation', '',
             'The fixed candidate A arm wins turn 4 at depth 8/unlimited;',
             'the original arm wins turn 3. All runs below exited 0 with no',
             'forecast divergence. The same seed and pinned job template were used.', '',
             '| Arm | Win turn | Digest | Units |', '|---|---:|---|---:|',
             f'| Candidate A | 4 | {A_DIGEST} | 4751 |',
             f'| Candidate original | 3 | {OLD_DIGEST} | 2232 |',
             f'| A with augmentation off | 3 | {OLD_DIGEST} | 2232 |',
             f'| Frozen i137 A | 4 | {A_DIGEST} | 4751 |', '',
             'The six other one-at-a-time A supporting-flag ablations all',
             'retain the A turn-4 digest. Turning either or both composite',
             'breakpoint flags off also retains the exact A turn-4 digest and',
             'units. The frozen pre-composite binary reproduces it. Therefore',
             'this failure predates the composite breakpoint change and is',
             'tied to the augmentation switch in this exact seed.', '',
             'Turn-2 FSW traces show that A enumerates a Wastes → Cloud → Emiel',
             'plan, but it realizes Hub → Cloud and delays Emiel. This',
             'enumeration alone does not identify why the turn-3 win was',
             'missed or how to fix it without losing useful lines.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({
        str(path.relative_to(stage)): sha256(path)
        for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
