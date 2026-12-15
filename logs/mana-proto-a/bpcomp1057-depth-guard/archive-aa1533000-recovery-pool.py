#!/usr/bin/env python3
"""Verify and archive the pooled fifth-population Alchemist depth-8 replays."""

import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FULL = S8 / 'bpcomp1057dg-full-shipped-1533000'
SOURCE = S8 / 'bpcomp1057dg-full-shipped-1533000-recover-AccomplishedAlchemist-pool6-cap8'
DEST = BASE / 'full-shipped-1533000-recover/AccomplishedAlchemist-pool6'
RUNNER = BASE / 'run-aa1533000-recovery-pool.py'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
FULL_MANIFEST_SHA = '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SEEDS = (1533153, 1533463, 1533526, 1533538, 1533689, 1533838)


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def full_row(stem, seed):
    win = FULL / 'wins' / (stem + '.wins')
    units = FULL / 'wins' / (stem + '.units')
    w = [line.split() for line in win.read_text().splitlines()
         if line.split() and int(line.split()[0]) == seed]
    u = [line.split() for line in units.read_text().splitlines()
         if line.split() and int(line.split()[0]) == seed]
    assert len(w) == len(u) == 1 and len(w[0]) == 3 and len(u[0]) == 2
    assert int(w[0][0]) == int(u[0][0]) == seed
    return {'wt': int(w[0][1]), 'digest': w[0][2], 'units': int(u[0][1])}


def main():
    assert not DEST.exists()
    assert sha256(FULL / 'manifest.json') == FULL_MANIFEST_SHA
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
    assert meta['runner_sha256'] == sha256(RUNNER)
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['full_manifest_sha256'] == FULL_MANIFEST_SHA
    assert meta['workers'] == 1 and meta['rss_cap_gb'] == 8
    assert meta['seeds'] == list(SEEDS) and meta['excluded_seed'] == 1533165
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                            'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert meta['cli_banners'] == len(SEEDS)
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == len(SEEDS)
    source_jobs = json.loads((FULL / 'manifest.json').read_text())['jobs']
    err = (SOURCE / 'batch.err').read_text()
    assert '[fd-diverge]' not in err
    assert len(re.findall(r'depth=8 budget=0ms source=cli', err)) == len(SEEDS)
    out = (SOURCE / 'batch.out').read_text()
    assert '=== BATCH done (6 jobs, 6 games) ===' in out
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == len(SEEDS)
    assert len(list((SOURCE / 'wins').glob('*.units'))) == len(SEEDS)
    assert len(list((SOURCE / 'traces').glob('*.json'))) == len(SEEDS)
    games = {}
    for seed, job in zip(SEEDS, manifest['jobs']):
        assert job['seed'] == job['game_index'] == seed and job['games'] == 1
        chunk = (seed - 1533000) // 10
        template = next(j for j in source_jobs
                        if j['name'] == f'trial__AccomplishedAlchemist_fresh_c{chunk}')
        assert job == {**template, 'name': f'trial__AccomplishedAlchemist_{seed}_d8b0',
                       'games': 1, 'seed': seed, 'game_index': seed, 'depth': 8,
                       'budget_ms': 0, 'ignore_play_profile': True}
        play = {arm: full_row(f'{arm}__AccomplishedAlchemist_fresh_c{chunk}', seed)
                for arm in ('old', 'trial')}
        assert meta['play'][str(seed)] == play
        assert play['trial']['wt'] > play['old']['wt']
        w = (SOURCE / 'wins' / (job['name'] + '.wins')).read_text().split()
        u = (SOURCE / 'wins' / (job['name'] + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == seed
        replay = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
        assert re.fullmatch('[0-9a-f]{16}', replay['digest'])
        assert meta['results'][str(seed)] == replay
        recovered = 0 < replay['wt'] <= play['old']['wt']
        assert meta['recovered'][str(seed)] == recovered
        trace = SOURCE / 'traces' / f'{job["name"]}_gi{seed}.json'
        trace_row = json.loads(trace.read_text())
        assert trace_row['seed'] == seed and trace_row['result']['turn'] == replay['wt']
        games[str(seed)] = {'target': f'AccomplishedAlchemist:{seed}', 'play': play,
                            'd8_replay': replay, 'recovered': recovered,
                            'engine_exit': 0, 'fd_lines': []}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists()
    stage.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(SOURCE, stage)
    (stage / 'result.json').write_text(json.dumps({
        'status': 'COMPLETE', 'population': 'full-shipped-1533000',
        'deck': 'AccomplishedAlchemist', 'full_manifest_sha256': FULL_MANIFEST_SHA,
        'runner_sha256': sha256(RUNNER), 'engine_exit': 0, 'games': games}, indent=2) + '\n')
    lines = ['# Pooled Alchemist depth-8 recoveries: fifth population', '',
             'Six exact-candidate A-later seeds ran as one single-worker batch',
             'at depth 8 with unlimited budget. The seventh later seed, 1533165,',
             'was already queued separately. Every pooled replay has a win/unit',
             'row and trace, and the engine exited 0 with no forecast divergence.', '',
             '| Seed | Original play | A play | A depth 8 | Recovered |',
             '|---:|---:|---:|---:|---|']
    for seed in SEEDS:
        row = games[str(seed)]
        lines.append(f'| {seed} | {row["play"]["old"]["wt"]} | '
                     f'{row["play"]["trial"]["wt"]} | '
                     f'{row["d8_replay"]["wt"]} | {row["recovered"]} |')
    lines += ['', 'Every play row matches the full population source. The archive',
              'retains the exact manifest, engine streams, six traces, and a',
              'SHA-256 receipt. No adoption/default/profile changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()},
                                                  indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'games': len(games),
                      'recovered': sum(row['recovered'] for row in games.values())}))


if __name__ == '__main__':
    main()
