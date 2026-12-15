#!/usr/bin/env python3
"""Replay the candidate's EDF composite fixtures on the isolated compact-filter variant."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
VARIANT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bloom')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
OUT = S8 / 'promotebloom-identity'
BINARY = VARIANT / 'build/Release/mtg'
MANIFEST_SHA = {
    'd8': '7929401a355c255fdeb7c9e4f0dff372829fb7f81af038055222a0d4a98c05b1',
    'play': 'de217f5d7ecc88f682ed731af435e8b0ed410b637cbd258ce8c2cc58a2537abe',
}
CANDIDATE_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
CANDIDATE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
BLOOM_TREE = 'df3e80b5394b42bbcee244283460064360e0ae4a'


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert BINARY.is_file()
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=VARIANT).strip()
    source_tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=VARIANT, text=True).strip()
    assert source_tree == BLOOM_TREE
    binary_sha = sha256(BINARY)
    baseline = {}
    for mode, digest in MANIFEST_SHA.items():
        folder = BASE / mode / 'guard1'
        manifest = folder / 'manifest.json'
        assert sha256(manifest) == digest
        meta = json.loads((folder / 'meta.json').read_text())
        assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0
        assert meta['binary_sha256'] == CANDIDATE_SHA and meta['source_tree'] == CANDIDATE_TREE
        jobs = json.loads(manifest.read_text())['jobs']
        assert len(jobs) == len(meta['results']) and all(job['games'] == 1 for job in jobs)
        baseline[mode] = (manifest, meta, jobs)

    OUT.mkdir(exist_ok=False)
    result = {'status': 'RUNNING', 'started_utc': utcnow(), 'variant_source_tree': source_tree,
              'variant_binary_sha256': binary_sha, 'candidate_binary_sha256': CANDIDATE_SHA,
              'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
              'slots': 1, 'rss_cap_gb': 4, 'runs': {}}
    (OUT / 'meta.json').write_text(json.dumps(result, indent=2) + '\n')
    try:
        for mode in ('play', 'd8'):
            manifest, base_meta, jobs = baseline[mode]
            dest = OUT / mode
            dest.mkdir()
            local_manifest = dest / 'manifest.json'
            local_manifest.write_bytes(manifest.read_bytes())
            env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
            env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                       MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
            cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(local_manifest), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
            with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
                rc = subprocess.call(cmd, cwd=VARIANT, env=env, stdout=stdout, stderr=stderr)
            assert rc == 0, (mode, rc)
            rows = {}
            for job in jobs:
                name = job['name']
                win = (dest / 'wins' / (name + '.wins')).read_text().split()
                units = (dest / 'wins' / (name + '.units')).read_text().split()
                assert len(win) == 3 and len(units) == 2
                assert int(win[0]) == int(units[0]) == job['seed']
                rows[name] = {'wt': int(win[1]), 'digest': win[2], 'units': int(units[1])}
            assert rows == base_meta['results'], mode
            fd = [line for line in (dest / 'batch.err').read_text().splitlines()
                  if '[fd-diverge]' in line]
            assert sorted(fd) == sorted(base_meta['fd_lines']), mode
            result['runs'][mode] = {'engine_exit': rc, 'jobs': len(jobs), 'games': sum(j['games'] for j in jobs),
                                    'exact_candidate_rows': True, 'exact_fd_lines': True,
                                    'results': rows, 'fd_lines': fd, 'completed_utc': utcnow()}
            (OUT / 'meta.json').write_text(json.dumps(result, indent=2) + '\n')
        result.update(status='COMPLETE', completed_utc=utcnow())
    except BaseException as error:
        result.update(status='FAILED', error=repr(error), completed_utc=utcnow())
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({'status': result['status'], 'runs': {k: (v['jobs'], v['games'])
                                                   for k, v in result['runs'].items()}}), flush=True)


if __name__ == '__main__':
    main()
