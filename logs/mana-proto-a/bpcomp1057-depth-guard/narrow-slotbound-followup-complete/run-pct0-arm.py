#!/usr/bin/env python3
"""The two MTG_AUG_ALLOWANCE_PCT=0 arms (binary mtg.inner5 = 623e2715c, HEAD:src 59c871ca4d2e: a06ccf523 plus the
native-tail key fix; the first identity run, on mtg.inner4, found that leak; PCT0_TAG suffixes the output directory) -- A refused in search
everywhere, so a budgeted search sees exactly the original's plan lists. argv[1]:

  identity  MTG_AUG_SPLIT_PLAYOUT=1: nothing of A may reach the game, so every game must equal the original arm
            (digest for digest). The strongest leak test of the split: any difference is base state that A's work
            (executor delta walks, shared stores) disturbed. Block 1542000 (original arm archived, and re-run in the
            rollouts-split screen's batch).
  reverse   MTG_AUG_SPLIT_PLAYOUT=0: A in the rollouts only, original search -- the USER's 2026-12-18 reverse comparison
            ("A in rollouts, comparing original vs A in search"). Blocks of the A-in-rollouts runs (inner3 P off):
            1541000, 1543000, 1544000, 1545000, 1550000, 1551000.

trial__ jobs (their per-job flags switch A on) in ONE pooled batch per arm; the A flags are process-wide (static env
reads, not per-job levers), so the two arms cannot share a batch. Job names carry k<block>__."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-inner')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SCRATCH / 'inner/mtg.inner5'
TREE = '59c871ca4d2e4daeb82194bfd91342245f53ee08'
MANIFESTS = {
    '1541000': ROOT / 'full-alpha-bloom-1541000-complete/manifest.json',
    '1542000': ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/manifest.json',
    '1543000': HERE / 'fresh1543000_slim_sidecar/block/manifest.json',
    '1544000': SCRATCH / 'allowance-p50-block1544000/manifest.json',
    '1545000': SCRATCH / 'allowance-p50-block1545000/manifest.json',
    '1550000': SCRATCH / 'inner3-paired-full/manifest.json',
    '1551000': SCRATCH / 'inner3-paired-full/manifest.json',
}
ARMS = {
    'identity': {'split_playout': '1', 'cohorts': ('1542000',)},
    'reverse': {'split_playout': '0', 'cohorts': ('1541000', '1543000', '1544000', '1545000', '1550000', '1551000')},
}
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


def main(arm):
    spec = ARMS[arm]
    out = SCRATCH / f'pct0-{arm}{os.environ.get("PCT0_TAG", "")}'
    assert not out.exists(), out
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SCRATCH / 'inner/mtg.inner5.SRC_TREE').read_text().strip() == TREE
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs = []
    for cohort in spec['cohorts']:
        sel = []
        for j in json.loads(MANIFESTS[cohort].read_text())['jobs']:
            name = j['name']
            if name.startswith('k'):
                block, rest = name.split('__', 1)
                if block != f'k{cohort}':
                    continue
                name = rest
            if name.startswith('trial__'):
                j = json.loads(json.dumps(j))
                j['name'] = f'k{cohort}__' + name
                sel.append(j)
        assert len(sel) == 6900 and sum(j['games'] for j in sel) == 69000, (cohort, len(sel))
        assert min(j['seed'] for j in sel) == int(cohort), cohort
        jobs += sel
    cost = {}
    for line in (HERE / 'inner3_p100_pooled/batch.out').read_text().splitlines():
        if ': played=' in line and ' cpu=' in line:
            d = deck_of(line.split(':', 1)[0])
            cost[d] = cost.get(d, 0) + int(line.rsplit('cpu=', 1)[1].split()[0])
    jobs.sort(key=lambda j: -cost[deck_of(j['name'])])
    assert len({j['name'] for j in jobs}) == len(jobs) == 6900 * len(spec['cohorts'])
    flags = json.loads(FLAGS_FROM.read_text())['flags']
    assert flags['MTG_AUG_ALLOWANCE'] == '1'
    flags['MTG_AUG_ALLOWANCE_PCT'] = '0'
    flags['MTG_AUG_SPLIT_LISTS'] = '1'
    flags['MTG_AUG_SPLIT_PLAYOUT'] = spec['split_playout']
    out.mkdir(parents=True)
    manifest = out / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    workers = len(os.sched_getaffinity(0))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'arm': arm,
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': sha(BINARY),
            'cohort_manifest_sha256': {c: sha(MANIFESTS[c]) for c in spec['cohorts']}, 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'cohorts': list(spec['cohorts']),
            'jobs': len(jobs), 'games': 10 * len(jobs), 'workers': workers, 'flags': flags}
    (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (out / 'batch.out').open('w') as so, (out / 'batch.err').open('w') as se:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                 '--game-log-dir', str(out / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        meta['engine_pid'] = proc.pid
        (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, 'workers', workers, flush=True)
        rc = proc.wait()
    meta.update(engine_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED', finished_utc=now())
    (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main(sys.argv[1])
