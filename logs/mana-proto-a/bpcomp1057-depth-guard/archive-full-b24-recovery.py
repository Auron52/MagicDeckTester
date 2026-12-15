#!/usr/bin/env python3
"""Validate and archive one candidate full-population A-later d8 replay."""

import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
POPULATIONS = {
    'full-b24-1525000': ('bpcomp1057dg-full-b24-1525000', 1525000,
                          'b02b63dc7dcb9ac20076032ec33404722ddbebb03e8a5fc82aadf8a63d99e8ef',
                          'full-b24-recover'),
    'full-b24-1526000': ('bpcomp1057dg-full-b24-1526000', 1526000,
                          'b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1',
                          'full-b24-1526000-recover'),
    'full-shipped-1532000': ('bpcomp1057dg-full-shipped-1532000', 1532000,
                             '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9',
                             'full-shipped-1532000-recover'),
    'full-shipped-1533000': ('bpcomp1057dg-full-shipped-1533000', 1533000,
                             '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103',
                             'full-shipped-1533000-recover'),
    'full-shipped-1534000': ('bpcomp1057dg-full-shipped-1534000', 1534000,
                             '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048',
                             'full-shipped-1534000-recover'),
}


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def row(path, seed, fields):
    found = [line.split() for line in path.read_text().splitlines()
             if line.split() and int(line.split()[0]) == seed]
    assert len(found) == 1 and len(found[0]) == fields, path
    return found[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', help='DECK:SEED')
    parser.add_argument('--cap-gb', type=int, default=12)
    parser.add_argument('--population', choices=POPULATIONS, default='full-b24-1525000')
    args = parser.parse_args()
    full_name, seed_base, manifest_sha, dest_name = POPULATIONS[args.population]
    full = S8 / full_name
    dest_root = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard' / dest_name
    deck, seed_text = args.target.rsplit(':', 1)
    seed = int(seed_text)
    assert seed_base <= seed < seed_base + 1000 and re.fullmatch(r'[A-Za-z0-9_]+', deck)
    source = S8 / f'{full_name}-recover-{deck}-{seed}-cap{args.cap_gb}'
    dest = dest_root / f'{deck}-{seed}'
    assert not dest.exists(), dest
    assert sha256(BINARY) == BINARY_SHA and sha256(full / 'manifest.json') == manifest_sha
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    meta = json.loads((source / 'meta.json').read_text())
    assert meta['status'] in ('COMPLETE', 'FAILED') and meta['target'] == args.target
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['full_manifest_sha256'] == manifest_sha
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == args.cap_gb
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    full_meta = json.loads((full / 'meta.json').read_text())
    assert full_meta['source_tree'] == SOURCE_TREE and full_meta['binary_sha256'] == BINARY_SHA
    full_jobs = json.loads((full / 'manifest.json').read_text())['jobs']
    if not (full / 'result.json').exists():
        assert meta.get('preflight_completed_deck') or meta.get('preflight_paired_seed')
        chunks = range(100) if meta.get('preflight_completed_deck') else [(seed - seed_base) // 10]
        for arm in ('old', 'trial'):
            for index in chunks:
                stem = f'{arm}__{deck}_fresh_c{index}'
                assert len((full / 'wins' / (stem + '.wins')).read_text().splitlines()) == 10
                assert len((full / 'wins' / (stem + '.units')).read_text().splitlines()) == 10
    chunk = (seed - seed_base) // 10
    play = {}
    for arm in ('old', 'trial'):
        template = next(job for job in full_jobs if job['name'] == f'{arm}__{deck}_fresh_c{chunk}')
        win = row(full / 'wins' / (template['name'] + '.wins'), seed, 3)
        unit = row(full / 'wins' / (template['name'] + '.units'), seed, 2)
        assert int(unit[0]) == seed
        play[arm] = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
    assert (play['old']['wt'], play['trial']['wt']) == (meta['play_old_wt'], meta['play_A_wt'])
    score = lambda wt: wt if wt > 0 else 9
    assert score(meta['play_A_wt']) > score(meta['play_old_wt'])
    manifest = json.loads((source / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 1
    job = manifest['jobs'][0]
    template = next(x for x in full_jobs if x['name'] == f'trial__{deck}_fresh_c{chunk}')
    assert job == {**template, 'name': f'trial__{deck}_{seed}_d8b0',
                   'games': 1, 'seed': seed, 'game_index': seed, 'depth': 8,
                   'budget_ms': 0, 'ignore_play_profile': True}
    err = (source / 'batch.err').read_text()
    assert len(re.findall(r'depth=8 budget=0ms source=cli', err)) == meta['cli_banners'] == 1
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    win_path = source / 'wins' / (job['name'] + '.wins')
    unit_path = source / 'wins' / (job['name'] + '.units')
    assert win_path.exists() == unit_path.exists()
    replay = None
    if win_path.exists():
        win = row(win_path, seed, 3)
        unit = row(unit_path, seed, 2)
        assert re.fullmatch('[0-9a-f]{16}', win[2])
        replay = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
    assert replay == meta['result']
    assert meta['recovered'] == ((0 < replay['wt'] <= meta['play_old_wt']) if replay else None)
    if meta['status'] == 'COMPLETE':
        assert meta['engine_own_exit'] == 0 and replay is not None
    else:
        assert meta['engine_own_exit'] != 0 or replay is None
    if (full / 'result.json').exists():
        full_result = json.loads((full / 'result.json').read_text())
        changes = [x for x in full_result['decks'][deck]['changes'] if x['gi'] == seed]
        assert len(changes) == 1 and changes[0]['kind'] in ('later', 'lost')
        assert (changes[0]['old_wt'], changes[0]['new_wt']) == (meta['play_old_wt'], meta['play_A_wt'])
    stage = dest.with_name(dest.name + '-staging')
    assert not stage.exists(), stage
    stage.parent.mkdir(parents=True, exist_ok=True)
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(source / name, stage / name)
    for name in ('wins', 'traces'):
        if (source / name).exists():
            shutil.copytree(source / name, stage / name)
    outcome = {'target': args.target, 'play': play, 'd8_replay': replay,
               'recovered': meta['recovered'], 'engine_exit': meta['engine_own_exit'],
               'fd_lines': fd}
    (stage / 'result.json').write_text(json.dumps(outcome, indent=2) + '\n')
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(dest)
    print(json.dumps({'archive': str(dest), 'recovered': meta['recovered'],
                      'engine_exit': meta['engine_own_exit'], 'fd_count': len(fd)}))


if __name__ == '__main__':
    main()
