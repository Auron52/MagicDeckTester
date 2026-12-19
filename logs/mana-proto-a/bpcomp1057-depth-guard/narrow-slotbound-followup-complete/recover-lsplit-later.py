#!/usr/bin/env python3
"""Replay every A-later game of the split-lists candidate's pooled screen (lsplit-p100-pooled) at exact depth 8 with
unlimited budget, on the candidate binary, in ONE pooled batch on the big slot (claude_box.lock). The plan-list split
and A-in-playouts are structural, so the m2 recoveries do not carry over."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
RUN = SCRATCH / 'lsplit-p100-pooled'
OUT = SCRATCH / 'lsplit-p100-pooled-recover'
# argv[1] == 'rest': lane re-run (2 workers, no big-slot lock) of the games the first replay did not finish (it was
# killed at its 30 GiB process cap with 7 long games in flight).
REST = len(__import__('sys').argv) > 1 and __import__('sys').argv[1] == 'rest'
DONE_DIR = OUT / 'wins'
if REST:
    OUT = SCRATCH / 'lsplit-p100-pooled-recover-rest'
BINARY = SOURCE / 'build/Release/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    prior = json.loads((RUN / 'meta.json').read_text())
    result = json.loads((RUN / 'result.json').read_text())
    assert prior['engine_exit'] == 0 and prior['binary_sha256'] == sha256(BINARY)
    if not REST:
        lock = LOCK.open('a+')
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    finished = {p.read_text().split()[0] for p in DONE_DIR.glob('*.wins')} if REST else set()
    source_jobs = json.loads((RUN / 'manifest.json').read_text())['jobs']
    jobs = []
    # DEFERRED (2026-12-19, stuck-run rule): both ran ~30 h at d8/b0 on the m2 binary without finishing
    # (allowance-p50-block1544000/1545000-recover); kept out so they do not hold the lane again.
    deferred = {'1544185', '1545011'} if REST else set()
    todo = [g for g in result['later'] if str(g[2]) not in finished and str(g[2]) not in deferred]
    for cohort, deck, seed, _old, _new in todo:
        source = [j for j in source_jobs if j['name'].startswith(f'k{cohort}__trial__{deck}_alpha_bloom_c')
                  and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(source) == 1, (cohort, deck, seed)
        job = dict(source[0])
        job['name'] = f"{job['name']}_d8b0_{seed}"
        job['seed'] = job['game_index'] = seed
        job.update(games=1, depth=8, budget_ms=0, ignore_play_profile=True)
        jobs.append(job)
    assert len({j['name'] for j in jobs}) == len(jobs) == len(todo)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(prior['flags'])
    flags['MTG_RSS_CAP_GB'] = os.environ.get('MTG_RSS_CAP_GB', '28') if REST else '30'
    # d8 b0 games can each reach ~8 GiB; 8 workers under one 30 GiB process cap (other sessions live).
    workers = min(2 if REST else 8, len(jobs))
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': prior['source_commit'],
            'source_tree': prior['source_tree'], 'binary_sha256': prior['binary_sha256'],
            'games': todo, 'deferred': sorted(deferred), 'manifest_sha256': sha256(manifest), 'runner_sha256': sha256(Path(__file__)),
            'jobs': len(jobs), 'workers': workers, 'worker_limit_reason': 'unlimited-depth replay memory',
            'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    with (OUT / 'batch.out').open('w') as so, (OUT / 'batch.err').open('w') as se:
        engine = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                   '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'jobs', len(jobs), flush=True)
        rc = engine.wait()
    meta.update(finished_utc=now(), engine_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED')
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
