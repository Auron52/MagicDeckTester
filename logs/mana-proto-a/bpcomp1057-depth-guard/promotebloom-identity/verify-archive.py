#!/usr/bin/env python3
"""Independently verify and archive the compact-filter EDF identity replay."""

import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
VARIANT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bloom')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SOURCE = S8 / 'promotebloom-identity'
DEST = BASE / 'promotebloom-identity-complete'
RUNNER = BASE / 'promotebloom-identity/run-identity.py'
BINARY = VARIANT / 'build/Release/mtg'
BINARY_SHA = '4424e8e141a0900fe8a6bcc9f5ba10c5da8ca86e0120867650ce2a9a6882a281'
SOURCE_TREE = 'df3e80b5394b42bbcee244283460064360e0ae4a'
COMMIT = 'e3dda2fa6'
FIXED_BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
MANIFEST_SHA = {'play': 'de217f5d7ecc88f682ed731af435e8b0ed410b637cbd258ce8c2cc58a2537abe',
                'd8': '7929401a355c255fdeb7c9e4f0dff372829fb7f81af038055222a0d4a98c05b1'}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists(), DEST
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', f'{COMMIT}:src'],
                                   cwd=VARIANT, text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'],
                                       cwd=VARIANT).strip()
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and set(meta['runs']) == {'play', 'd8'}
    assert meta['variant_source_tree'] == SOURCE_TREE
    assert meta['variant_binary_sha256'] == BINARY_SHA
    assert meta['candidate_binary_sha256'] == FIXED_BINARY_SHA
    assert meta['slots'] == 1 and meta['rss_cap_gb'] == 4
    assert meta['shared_engine_flags'] == {
        'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    total = 0
    for mode in ('play', 'd8'):
        folder = SOURCE / mode
        baseline = BASE / mode / 'guard1'
        manifest = folder / 'manifest.json'
        assert sha256(manifest) == sha256(baseline / 'manifest.json') == MANIFEST_SHA[mode]
        jobs = json.loads(manifest.read_text())['jobs']
        original = json.loads((baseline / 'meta.json').read_text())
        run = meta['runs'][mode]
        assert original['status'] == 'COMPLETE' and original['engine_exit'] == 0
        assert original['binary_sha256'] == FIXED_BINARY_SHA
        assert run['engine_exit'] == 0 and run['jobs'] == run['games'] == len(jobs)
        assert run['exact_candidate_rows'] is True and run['exact_fd_lines'] is True
        assert set(run['results']) == set(original['results']) == {j['name'] for j in jobs}
        assert len(list((folder / 'wins').glob('*.wins'))) == len(jobs)
        assert len(list((folder / 'wins').glob('*.units'))) == len(jobs)
        for job in jobs:
            assert job['games'] == 1
            name = job['name']
            win = (folder / 'wins' / (name + '.wins')).read_text().split()
            units = (folder / 'wins' / (name + '.units')).read_text().split()
            assert len(win) == 3 and len(units) == 2
            assert int(win[0]) == int(units[0]) == job['seed']
            assert re.fullmatch(r'[0-9a-f]{16}', win[2])
            row = {'wt': int(win[1]), 'digest': win[2], 'units': int(units[1])}
            assert row == run['results'][name] == original['results'][name]
            total += 1
        fd = [line for line in (folder / 'batch.err').read_text().splitlines()
              if '[fd-diverge]' in line]
        assert sorted(fd) == sorted(run['fd_lines']) == sorted(original['fd_lines'])
    assert total == 13

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    shutil.copy2(SOURCE / 'meta.json', stage / 'meta.json')
    shutil.copy2(RUNNER, stage / 'run-identity.py')
    for mode in ('play', 'd8'):
        shutil.copytree(SOURCE / mode, stage / mode)
    lines = ['# Compact-filter EDF identity screen', '',
             f'Isolated branch commit `{COMMIT}`, source tree `{SOURCE_TREE}`,',
             f'Release binary SHA-256 `{BINARY_SHA}`.', '',
             'The candidate\'s exact archived EDF fixture manifests were replayed:',
             'seven play-setting jobs and six depth-8/unlimited jobs, one worker,',
             'both composite and depth-guard flags on, 4 GiB RSS cap.',
             '**All 13 win turns, digests, search units and forecast-divergence',
             'lines match the fixed candidate exactly; both batches exit 0.**', '',
             'This focused identity check is not an all-deck quality sample or',
             'a recovery verdict for Alchemist 1523401. The compact filter is',
             'experimental and no shared default or adoption state changed.',
             'Raw manifests, engine streams and per-game rows are retained here.']
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    receipt = {'variant_commit': COMMIT, 'variant_source_tree': SOURCE_TREE,
               'variant_binary_sha256': BINARY_SHA,
               'fixed_candidate_binary_sha256': FIXED_BINARY_SHA,
               'files_sha256': {str(path.relative_to(stage)): sha256(path)
                                for path in sorted(stage.rglob('*')) if path.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'verified_jobs': total,
                      'play_jobs': 7, 'depth8_jobs': 6}), flush=True)


if __name__ == '__main__':
    main()
