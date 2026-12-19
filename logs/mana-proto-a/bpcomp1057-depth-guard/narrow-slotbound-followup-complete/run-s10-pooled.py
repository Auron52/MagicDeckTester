#!/usr/bin/env python3
"""Screen S10 (2026-12-19): S (rollouts split, MTG_AUG_SPLIT_LISTS=1 + MTG_AUG_SPLIT_PLAYOUT=1, PCT=100) on mtg.inner10 =
wip/mana-proto-a-payfix-20261219 d0fa9cb20 (HEAD:src 59f53dff): inner7 + the latch fix d949dcdaa + the executor following the
searched certificate (b8e0c1e0c; fixes the A-only fds AA 1544185 / Niv 1541369) + augmeter (d0fa9cb20: A's priced work kept off
the base search's priced meter; fixes the outright losses Hinata 1543458 / 1544019, BloodSun 1545533). PRICED=1 in the environment
adds MTG_AUG_ALLOWANCE_PRICED_NS=28300 (screen Q10) and writes to a separate run dir.
Same jobs as S and Q: the trial__ arms of 1541000, 1542000, 1543000, 1544000, 1545000, 1550000 and 1551000 plus the old__ arm of
1542000, in ONE pooled batch. With the latch fixed the old__ arm must equal the archived 1542000 original digest-for-digest."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
PRICED = os.environ.get('PRICED') == '1'
BINARY = SCRATCH / 'inner/mtg.inner10'
BINARY_SHA = '043d80b25e455cfd74782ac946d490a276f0f90d4dec69fc2d326113771c10d9'
TREE = '59f53dff3056fa5e5df73821336bce9a50441239'
OUT = SCRATCH / ('s10-priced-p100-pooled' if PRICED else 's10-p100-pooled')
COHORTS = {
    '1541000': ROOT / 'full-alpha-bloom-1541000-complete/manifest.json',
    '1542000': ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/manifest.json',
    '1543000': HERE / 'fresh1543000_slim_sidecar/block/manifest.json',
    '1544000': SCRATCH / 'allowance-p50-block1544000/manifest.json',
    '1545000': SCRATCH / 'allowance-p50-block1545000/manifest.json',
    '1550000': SCRATCH / 'inner3-paired-full/manifest.json',
    '1551000': SCRATCH / 'inner3-paired-full/manifest.json',
}
OLD_ARMS = ('1542000',)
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
    assert (SCRATCH / 'inner/mtg.inner10.SRC_TREE').read_text().strip() == TREE
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs = []
    for cohort, path in COHORTS.items():
        arms = ('trial', 'old') if cohort in OLD_ARMS else ('trial',)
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
    n = 6900 * (len(COHORTS) + len(OLD_ARMS))
    assert len({j['name'] for j in jobs}) == len(jobs) == n
    flags = json.loads(FLAGS_FROM.read_text())['flags']
    assert flags['MTG_AUG_ALLOWANCE'] == '1'
    flags['MTG_AUG_ALLOWANCE_PCT'] = '100'
    flags['MTG_AUG_SPLIT_LISTS'] = '1'
    flags['MTG_AUG_SPLIT_PLAYOUT'] = '1'
    if PRICED:
        flags['MTG_AUG_ALLOWANCE_PRICED_NS'] = '28300'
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
