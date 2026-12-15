#!/usr/bin/env python3
"""Check and archive the compact-filter build and unit-screen streams."""

import gzip
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
VARIANT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bloom')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'promotebloom-gates'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/promotebloom-unit-screen'
COMMIT = 'e3dda2fa6'
TREE = 'df3e80b5394b42bbcee244283460064360e0ae4a'
ENGINE_SHA = '4424e8e141a0900fe8a6bcc9f5ba10c5da8ca86e0120867650ce2a9a6882a281'
TEST_SHA = '7c991e689baa934935113fc30e9d9dc1beea1f0c845b4215954c0f33207317ee'
EXPECTED = {'bp': (10, 246), 'fit': (1, 12), 'full': (4867, 3858795)}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists(), DEST
    assert sha256(VARIANT / 'build/Release/mtg') == ENGINE_SHA
    assert sha256(VARIANT / 'build/Release/mtg-test') == TEST_SHA
    assert subprocess.check_output(['git', 'rev-parse', f'{COMMIT}:src'],
                                   cwd=VARIANT, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test'],
                                       cwd=VARIANT).strip()
    build = (S8 / 'promotebloom-build.log').read_text()
    assert '[441/441] Linking CXX executable Release/mtg-test' in build
    assert '[439/441] Linking CXX executable Release/mtg' in build
    assert '>>> done: build/Release/  (config=Release, optimized)' in build
    assert 'FAILED:' not in build and 'error:' not in build
    for name, (cases, assertions) in EXPECTED.items():
        out = (SOURCE / (name + '.out')).read_text()
        err = (SOURCE / (name + '.err')).read_text()
        assert '[doctest] Status: SUCCESS!' in out
        assert re.search(rf'\[doctest\] test cases:\s+{cases} \|\s+{cases} passed \| 0 failed', out)
        assert re.search(rf'\[doctest\] assertions:\s+{assertions} \|\s+{assertions} passed \| 0 failed', out)
        assert 'box_lane:' in err and 'running on 1 slot(s)' in err
        assert 'ERROR:' not in err

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name, path in [('build.log', S8 / 'promotebloom-build.log')]:
        with path.open('rb') as src, gzip.open(stage / (name + '.gz'), 'wb') as dst:
            shutil.copyfileobj(src, dst)
    for case in EXPECTED:
        for suffix in ('out', 'err'):
            path = SOURCE / (case + '.' + suffix)
            with path.open('rb') as src, gzip.open(stage / (case + '.' + suffix + '.gz'), 'wb') as dst:
                shutil.copyfileobj(src, dst)
    meta = {'status': 'COMPLETE', 'variant_commit': COMMIT, 'source_tree': TREE,
            'engine_binary_sha256': ENGINE_SHA, 'test_binary_sha256': TEST_SHA,
            'focused_bp': {'cases_passed': 10, 'assertions_passed': 246},
            'focused_fit': {'cases_passed': 1, 'assertions_passed': 12},
            'full_suite': {'cases_passed': 4867, 'assertions_passed': 3858795},
            'command_exits_observed': {'build': 0, 'bp': 0, 'fit': 0, 'full': 0}}
    (stage / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    lines = ['# Compact-filter Release build and unit screen', '',
             f'Experimental branch `{COMMIT}`; engine source tree `{TREE}`.',
             f'Engine SHA-256 `{ENGINE_SHA}`; test binary SHA-256 `{TEST_SHA}`.',
             'The two-slot Release build completed with exit 0.',
             'The focused breakpoint tests passed **10/10 cases and 246/246 assertions**.',
             'The corrected FIT replay passed **1/1 case and 12/12 assertions**.',
             'The complete unit suite passed **4,867/4,867 cases and',
             '3,858,795/3,858,795 assertions**, exit 0.', '',
             'The compressed build and test streams and SHA-256 receipt are retained here.',
             'This is an experimental memory-index verification, not an adoption decision.']
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    (stage / 'receipt.json').write_text(json.dumps({
        'files_sha256': {str(path.relative_to(stage)): sha256(path)
                         for path in sorted(stage.rglob('*')) if path.is_file()}}, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'full_cases': 4867,
                      'full_assertions': 3858795}), flush=True)


if __name__ == '__main__':
    main()
