#!/usr/bin/env python3
"""Validate and archive a terminal candidate d8 replay of older AA seed 1523401."""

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
DEST_ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-d8'
PLAY = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-play'
JOB = 'trial__AccomplishedAlchemist_1523401_d8b0'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
PLAY_SHA = '624b91dc551d62725ce2abfbf4cbfc1c0e051188cf74fa0b1501a620c705c114'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cap-gb', type=int, default=12)
    parser.add_argument('--mem-budget-mb', type=int)
    args = parser.parse_args()
    assert 1 <= args.cap_gb <= 36
    assert args.mem_budget_mb in (None, 8192)
    suffix = f'-mem8-cap{args.cap_gb}' if args.mem_budget_mb else f'-cap{args.cap_gb}'
    source = S8 / f'bpcomp1057dg-oldaa-d8-1523401{suffix}'
    dest = DEST_ROOT / (f'1523401{suffix}' if args.mem_budget_mb else
                        '1523401' if args.cap_gb == 12 else f'1523401-cap{args.cap_gb}')
    assert not dest.exists(), f'archive exists: {dest}'
    meta = json.loads((source / 'meta.json').read_text())
    assert meta['status'] in ('COMPLETE', 'FAILED'), 'source replay still running'
    assert meta['seed'] == 1523401 and meta['rss_cap_gb'] == args.cap_gb and meta['workers'] == 1
    assert meta.get('mem_budget_mb') == args.mem_budget_mb
    assert meta['binary'] == str(S8 / 'bpcomp1057/mtg-bpc1-dg')
    assert meta['binary_sha256'] == BINARY_SHA and sha256(Path(meta['binary'])) == BINARY_SHA
    assert meta['source_tree'] == SOURCE_TREE
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    assert meta['play_manifest_sha256'] == PLAY_SHA and sha256(PLAY / 'manifest.json') == PLAY_SHA
    assert (meta['play_old_wt'], meta['play_A_wt']) == (4, 5)
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    manifest = json.loads((source / 'manifest.json').read_text())
    assert len(manifest['jobs']) == 1
    job = manifest['jobs'][0]
    assert job['name'] == JOB and job['seed'] == job['game_index'] == 1523401 and job['games'] == 1
    assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile'] is True
    play_job = next(x for x in json.loads((PLAY / 'manifest.json').read_text())['jobs']
                    if x['name'] == 'trial__AccomplishedAlchemist_1523401_play')
    common = {k: v for k, v in job.items() if k not in ('name', 'depth', 'budget_ms', 'ignore_play_profile')}
    assert common == {k: v for k, v in play_job.items() if k != 'name'}
    err = (source / 'batch.err').read_text()
    if args.mem_budget_mb:
        assert 'budget=8192MB' in err
    banners = re.findall(r'depth=8 budget=0ms source=cli', err)
    assert len(banners) == meta['cli_banners'] == 1
    fd_lines = [line for line in err.splitlines() if '[fd-diverge]' in line]
    assert fd_lines == meta['fd_lines']
    wins = source / 'wins' / (JOB + '.wins')
    units = source / 'wins' / (JOB + '.units')
    assert wins.exists() == units.exists(), 'partial win/unit pair'
    result = None
    if wins.exists():
        w, u = wins.read_text().split(), units.read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == 1523401
        assert re.fullmatch(r'[0-9a-f]{16}', w[2])
        result = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    assert result == meta['result']
    assert meta['recovered'] == ((0 < result['wt'] <= meta['play_old_wt']) if result else None)
    if meta['status'] == 'COMPLETE':
        assert meta['engine_own_exit'] == 0 and result is not None
    else:
        assert meta['engine_own_exit'] != 0 or result is None
    stage = dest.with_name(dest.name + '-staging')
    assert not stage.exists(), f'staging exists: {stage}'
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(source / name, stage / name)
    for name in ('wins', 'traces'):
        if (source / name).exists():
            shutil.copytree(source / name, stage / name)
    receipt = {'scope': f'candidate older AA 1523401 A-only d8 recovery cap {args.cap_gb} GiB '
                        f'cache budget {args.mem_budget_mb or "default"} MiB',
               'files': {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(dest)
    verdict = ('recovers' if meta['recovered'] else 'does not recover') if meta['status'] == 'COMPLETE' else 'inconclusive'
    print(json.dumps({'archive': str(dest), 'engine_exit': meta['engine_own_exit'],
                      'result': result, 'verdict': verdict, 'fd_count': len(fd_lines)}))


if __name__ == '__main__':
    main()
