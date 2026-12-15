#!/usr/bin/env python3
"""Verify and archive the terminal isolated promotion-index Alchemist replay."""

import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
VARIANT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-promotehash')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'promotehash-aa1523401-cap6'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/promotehash-aa1523401/cap6'
PREDECESSOR = S8 / 'bpcomp1057dg-oldaa-d8-1523401-cap24'
BINARY = VARIANT / 'build/Release/mtg'
BINARY_SHA = 'df02cab21f3b757df3362e213fd2cbecc04f73bd71aefd33b5015424529a50b9'
SOURCE_TREE = 'e4b0dd5d8126f931e8b0e9195e11cf4d8c439504'
JOB = 'trial__AccomplishedAlchemist_1523401_d8b0'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] in ('COMPLETE', 'FAILED'), 'variant engine is still queued or running'
    assert meta['seed'] == 1523401 and meta['rss_cap_gb'] == 6 and meta['workers'] == 1
    assert meta['variant_commit'] == 'b399ad4c3' and meta['variant_source_tree'] == SOURCE_TREE
    assert subprocess.check_output(['git', 'rev-parse', 'b399ad4c3:src'], cwd=VARIANT, text=True).strip() == SOURCE_TREE
    assert meta['binary_sha256'] == BINARY_SHA and sha256(BINARY) == BINARY_SHA
    assert meta['source_candidate_binary_sha256'] == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    assert (meta['play_old_wt'], meta['play_A_wt']) == (4, 5)
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert sha256(SOURCE / 'manifest.json') == meta['source_manifest_sha256']
    assert (SOURCE / 'manifest.json').read_bytes() == (PREDECESSOR / 'manifest.json').read_bytes()
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert len(manifest['jobs']) == 1
    job = manifest['jobs'][0]
    assert job['name'] == JOB and job['games'] == 1 and job['seed'] == job['game_index'] == 1523401
    assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile'] is True
    err = (SOURCE / 'batch.err').read_text()
    assert len(re.findall(r'depth=8 budget=0ms source=cli', err)) == meta['cli_banners'] == 1
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    assert fd == meta['fd_lines']
    win = SOURCE / 'wins' / (JOB + '.wins')
    units = SOURCE / 'wins' / (JOB + '.units')
    assert win.exists() == units.exists(), 'partial win/unit pair'
    result = None
    if win.exists():
        w, u = win.read_text().split(), units.read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == 1523401
        assert re.fullmatch(r'[0-9a-f]{16}', w[2])
        result = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    assert result == meta['result']
    assert meta['recovered'] == ((result['wt'] <= 4) if result else None)
    if meta['status'] == 'COMPLETE':
        assert meta['engine_exit'] == 0 and result is not None
    else:
        assert meta['engine_exit'] != 0 or result is None

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(SOURCE / name, stage / name)
    for name in ('wins', 'traces'):
        if (SOURCE / name).exists():
            shutil.copytree(SOURCE / name, stage / name)
    receipt = {'scope': 'isolated promotion-index variant A-only AA 1523401 d8/unlimited, 6 GiB cap',
               'files': {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    verdict = ('recovers' if meta['recovered'] else 'does not recover') if meta['status'] == 'COMPLETE' else 'inconclusive'
    print(json.dumps({'archive': str(DEST), 'engine_exit': meta['engine_exit'],
                      'result': result, 'verdict': verdict, 'FD': len(fd)}), flush=True)


if __name__ == '__main__':
    main()
