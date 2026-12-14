#!/usr/bin/env python3
"""Validate and archive both d8/unlimited Jumbo 1522949 replays."""

import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-jumbo-1522949-d8'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-1522949-d8-complete'
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-i137five-complete/manifest.json'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
SOURCE_SHA = 'a46450423489944476e3d4e94854c666936a2043fe85e8b8f4a23dadcb01db0e'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SEED = 1522949


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0
    assert meta['seed'] == SEED and meta['workers'] == 1 and meta['rss_cap_gb'] == 12
    assert meta['source_manifest_sha256'] == sha256(BASE) == SOURCE_SHA
    assert meta['binary_sha256'] == sha256(BINARY) == BINARY_SHA
    assert meta['source_tree'] == subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    source_jobs = json.loads(BASE.read_text())['jobs']
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 2
    result = {}
    for job in manifest['jobs']:
        arm = job['name'].split('__', 1)[0]
        assert arm in ('old', 'trial') and job['name'] == f'{arm}__JumboCactuar_{SEED}_d8b0'
        template = next(x for x in source_jobs if x['name'] == f'{arm}__JumboCactuar_fresh_c394')
        assert job == {**template, 'name': job['name'], 'games': 1,
                       'seed': SEED, 'game_index': SEED, 'depth': 8,
                       'budget_ms': 0, 'ignore_play_profile': True}
        win = (SOURCE / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit = (SOURCE / 'wins' / (job['name'] + '.units')).read_text().split()
        assert len(win) == 3 and len(unit) == 2 and int(win[0]) == int(unit[0]) == SEED
        assert re.fullmatch('[0-9a-f]{16}', win[2])
        result[arm] = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
        assert (SOURCE / 'traces' / f'{job["name"]}_gi{SEED}.json').exists()
    assert set(result) == {'old', 'trial'}
    err = (SOURCE / 'batch.err').read_text()
    banners = re.findall(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=([^\n]+)$', err, re.MULTILINE)
    assert len(banners) == 2 and {row[0] for row in banners} == {x['name'] for x in manifest['jobs']}
    assert all(depth == '8' and budget == '0' and origin.startswith('cli')
               for _, depth, budget, origin in banners)
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    assert result['old']['wt'] == result['trial']['wt'] == 4
    assert result['old']['digest'] == result['trial']['digest']
    outcome = {'status': 'COMPLETE', 'seed': SEED, 'play_b20_turns': {'old': 4, 'trial': 4},
               'play_b24_to_b40_turns': {'old': 5, 'trial': 5},
               'd8': result, 'cli_banners': len(banners), 'fd_lines': fd}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(SOURCE / name, stage / name)
    for name in ('wins', 'traces'):
        shutil.copytree(SOURCE / name, stage / name)
    (stage / 'result.json').write_text(json.dumps(outcome, indent=2) + '\n')
    lines = ['# Jumbo seed 1522949: depth-8/unlimited check', '',
             'The composite candidate replayed both exact 5,000-seed Jumbo templates',
             'at depth 8 and unlimited budget, with one worker and pinned source,',
             'binary and shared flags. Both jobs exited 0 with exact CLI banners',
             f'and {len(fd)} forecast divergences.', '',
             '| Setting | Original turn | A turn |', '|---|---:|---:|',
             '| Play depth 6, 20 ms | 4 | 4 |',
             '| Play depth 6, 24–40 ms | 5 | 5 |',
             f'| Depth 8, unlimited | **{result["old"]["wt"]}** | **{result["trial"]["wt"]}** |', '',
             f'Depth-8 digest is identical in both arms: `{result["old"]["digest"]}`.',
             'Thus the turn-4 line is reachable at depth 8/unlimited; the shared',
             '24–40 ms regression is a finite-budget choice effect on this seed.',
             'This does not make the 24 ms profile a shipped setting or establish',
             'its causal CPU cost. No shared default changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
