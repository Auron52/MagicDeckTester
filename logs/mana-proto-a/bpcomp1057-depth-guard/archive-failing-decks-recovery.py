#!/usr/bin/env python3
"""Validate and archive one fresh Dragonstorm/Goblins candidate d8 replay."""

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
FULL = S8 / 'bpcomp1057dg-failing-decks-fresh-1527000'
DEST_ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-recover'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
MANIFEST_SHA = '445e19e6232045a28cd2361bd482a28abac76aea53f73b5034b8ce3b11feeb5a'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def row(path, seed, fields):
    rows = [parts for line in path.read_text().splitlines()
            if len(parts := line.split()) == fields and int(parts[0]) == seed]
    assert len(rows) == 1, path
    return rows[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cap-gb', type=int, default=4)
    parser.add_argument('target', help='Dragonstorm:SEED or Goblins:SEED')
    args = parser.parse_args()
    deck, seed_text = args.target.rsplit(':', 1)
    seed = int(seed_text)
    assert deck in ('Dragonstorm', 'Goblins') and 1527000 <= seed < 1532000
    assert 1 <= args.cap_gb <= 36
    source = S8 / f'bpcomp1057dg-failing-decks-fresh-recover-{deck}-{seed}-cap{args.cap_gb}'
    dest = DEST_ROOT / f'{deck}-{seed}-cap{args.cap_gb}'
    assert not dest.exists(), dest
    assert sha256(FULL / 'manifest.json') == MANIFEST_SHA and sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    meta = json.loads((source / 'meta.json').read_text())
    assert meta['status'] in ('COMPLETE', 'FAILED') and meta['target'] == args.target
    assert meta['full_manifest_sha256'] == MANIFEST_SHA
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == args.cap_gb
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                           'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    chunk = (seed - 1527000) // 10
    full_jobs = json.loads((FULL / 'manifest.json').read_text())['jobs']
    play = {}
    for arm in ('old', 'trial'):
        name = f'{arm}__{deck}_fresh_c{chunk}'
        template = next(job for job in full_jobs if job['name'] == name)
        win = row(FULL / 'wins' / (name + '.wins'), seed, 3)
        unit = row(FULL / 'wins' / (name + '.units'), seed, 2)
        assert int(unit[0]) == seed
        play[arm] = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
        if arm == 'trial':
            trial_template = template
    assert play == meta['play']
    score = lambda turn: turn if turn > 0 else 9
    assert score(play['trial']['wt']) > score(play['old']['wt'])
    manifest = json.loads((source / 'manifest.json').read_text())
    assert manifest == {'same_seed_inflight': 0, 'jobs': [
        {**trial_template, 'name': f'trial__{deck}_{seed}_d8b0',
         'games': 1, 'seed': seed, 'game_index': seed, 'depth': 8,
         'budget_ms': 0, 'ignore_play_profile': True}]}
    err = (source / 'batch.err').read_text()
    assert len(re.findall(r'depth=8 budget=0ms source=cli', err)) == meta['cli_banners'] == 1
    fd_lines = [line for line in err.splitlines() if '[fd-diverge]' in line]
    assert fd_lines == meta['fd_lines']
    job_name = manifest['jobs'][0]['name']
    win_path = source / 'wins' / (job_name + '.wins')
    unit_path = source / 'wins' / (job_name + '.units')
    assert win_path.exists() == unit_path.exists()
    result = None
    if win_path.exists():
        win = row(win_path, seed, 3)
        unit = row(unit_path, seed, 2)
        assert re.fullmatch(r'[0-9a-f]{16}', win[2]) and int(unit[0]) == seed
        result = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
    assert result == meta['result']
    assert meta['recovered'] == ((0 < result['wt'] <= play['old']['wt']) if result else None)
    if meta['status'] == 'COMPLETE':
        assert meta['engine_own_exit'] == 0 and result is not None
    else:
        assert meta['engine_own_exit'] != 0 or result is None
    if (FULL / 'result.json').exists():
        full_result = json.loads((FULL / 'result.json').read_text())
        changes = [row for row in full_result['decks'][deck]['paired_turn_changes']
                   if row['seed'] == seed]
        assert len(changes) == 1
        assert (changes[0]['old_wt'], changes[0]['trial_wt']) == (
            play['old']['wt'], play['trial']['wt'])

    stage = dest.with_name(dest.name + '-staging')
    assert not stage.exists(), stage
    stage.parent.mkdir(parents=True, exist_ok=True)
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(source / name, stage / name)
    for name in ('wins', 'traces'):
        if (source / name).exists():
            shutil.copytree(source / name, stage / name)
    outcome = {'target': args.target, 'play': play, 'd8_replay': result,
               'recovered': meta['recovered'], 'engine_exit': meta['engine_own_exit'],
               'fd_lines': fd_lines}
    (stage / 'result.json').write_text(json.dumps(outcome, indent=2) + '\n')
    (stage / 'receipt.json').write_text(json.dumps(
        {str(path.relative_to(stage)): sha256(path)
         for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(dest)
    verdict = ('recovers' if meta['recovered'] else 'does not recover') if meta['status'] == 'COMPLETE' else 'inconclusive'
    print(json.dumps({'archive': str(dest), 'verdict': verdict,
                      'engine_exit': meta['engine_own_exit'], 'fd_count': len(fd_lines)}))


if __name__ == '__main__':
    main()
