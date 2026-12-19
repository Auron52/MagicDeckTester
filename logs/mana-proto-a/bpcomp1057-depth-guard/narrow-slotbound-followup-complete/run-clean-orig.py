#!/usr/bin/env python3
"""Clean original arms for the full-suite paired blocks 1550000 and 1551000 (2026-12-19). Their same-batch original arms
(inner3-paired-full) ran in a MIXED batch on a binary whose augview::Split() latched the first game's per-job
MTG_MANA_SOLVER_AUGMENT process-wide, so original games after an A game took the split enumeration (proved on 1542000:
90 of 69,000 drifted; all 90 reproduce the archived original alone). This re-runs ONLY the old__ arms, in an A-off-only
batch, on mtg.inner8 (d949dcdaa, the latch removed). With A off and no A job in the process, the original path is the
original engine's (the 90/90 re-run). Same flags as S/Q."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-inner')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SCRATCH / 'inner/mtg.inner8'
BINARY_SHA = '13bc5d5d19982fe2d7930226d62136b8fa04991c1048a92c6d0a39a39133c16b'
TREE = '9e21ce99b3666de360ff3157307405579546c8ff'
OUT = SCRATCH / 'clean-orig-1550-1551'
COHORTS = {
    '1550000': SCRATCH / 'inner3-paired-full/manifest.json',
    '1551000': SCRATCH / 'inner3-paired-full/manifest.json',
}
OLD_ARMS = ('1550000', '1551000')
FLAGS_FROM = SCRATCH / 'allowance-p50-published/meta.json'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def deck_of(name):
    return name.rsplit('__', 1)[1].rsplit('_alpha_bloom_c', 1)[0]


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert sha(BINARY) == BINARY_SHA
    assert (SCRATCH / 'inner/mtg.inner8.SRC_TREE').read_text().strip() == TREE
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs = []
    for cohort, path in COHORTS.items():
        arms = ('old',)
        for arm in arms:
            sel = []
            for j in json.loads(path.read_text())['jobs']:
                name = j['name']
                if name.startswith('k'):
                    block, rest = name.split('__', 1)
                    if block != f'k{cohort}':
                        continue
                    name = rest
                if name.startswith(f'{arm}__'):
                    j = json.loads(json.dumps(j))
                    j['name'] = f'k{cohort}__' + name
                    sel.append(j)
            assert len(sel) == 6900 and sum(j['games'] for j in sel) == 69000, (cohort, arm, len(sel))
            assert min(j['seed'] for j in sel) == int(cohort), cohort
            jobs += sel
    cost = {}
    for line in (HERE / 'inner3_p100_pooled/batch.out').read_text().splitlines():
        if ': played=' in line and ' cpu=' in line:
            d = deck_of(line.split(':', 1)[0])
            cost[d] = cost.get(d, 0) + int(line.rsplit('cpu=', 1)[1].split()[0])
    jobs.sort(key=lambda j: -cost[deck_of(j['name'])])
    assert all('__old__' in j['name'] for j in jobs)
    n = 6900 * len(OLD_ARMS)
    assert len({j['name'] for j in jobs}) == len(jobs) == n
    flags = json.loads(FLAGS_FROM.read_text())['flags']
    assert flags['MTG_AUG_ALLOWANCE'] == '1'
    flags['MTG_AUG_ALLOWANCE_PCT'] = '100'
    flags['MTG_AUG_SPLIT_LISTS'] = '1'
    flags['MTG_AUG_SPLIT_PLAYOUT'] = '1'
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    workers = len(os.sched_getaffinity(0))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': BINARY_SHA,
            'cohort_manifest_sha256': {c: sha(p) for c, p in COHORTS.items()}, 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'cohorts': list(COHORTS), 'old_arms': list(OLD_ARMS),
            'jobs': len(jobs), 'games': 10 * len(jobs), 'workers': workers, 'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as so, (OUT / 'batch.err').open('w') as se:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                 '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, 'workers', workers, flush=True)
        rc = proc.wait()
    meta.update(engine_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED', finished_utc=now())
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
