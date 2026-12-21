#!/usr/bin/env python3
"""Held-out screen of the NATIVE same-plan haste prototype (2026-12-20; a-benefit study, wip/native-haste-seq-20261220
04ceda0c8, HEAD:src 30c37e69, MTG_SAME_PLAN_HASTE_SEQ default ON), A OFF. Question: does a small native fix recover A's
Elves gain (S10 Elves -119 over seven blocks) at no per-deck loss? The prototype was developed on blocks 1552000/1553000,
so the seven S10 blocks are held out for it.

The flag is read through `static const` EnvOn, so it cannot be toggled per job inside one process: the OFF arm is the
archived original of each block (deterministic; the agent verified flag-off == A-off digest-for-digest on 37 games).
Jobs: every deck on 1542000 (catches any unexpected mover) + Elves and Fungus on the six other S10 blocks. Same process
env as S10P (A off in every job). CPU baseline: S10P's old arm of 1542000 (a different batch on the same saturated box;
approximate, stated as such)."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/native-haste-seq')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FROM = SCRATCH / 's10-priced-p100-pooled'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SCRATCH / 'inner/mtg.hasteseq'
BINARY_SHA = 'e240da8c28a5cd658f778057ead3676fad6459082073bdfcbff6cdf7bc979de0'
TREE = '30c37e693c8f4f726d7b959d563cfabbbb08caaf'
OUT = SCRATCH / 'hasteseq'
WIDE = ('Elves', 'Fungus')
OLD_FLAGS = {'MTG_MANA_SOLVER_PLAY': False, 'MTG_MANA_SOLVER_AUGMENT_EXT': False}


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
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs = []
    for j in json.loads((FROM / 'manifest.json').read_text())['jobs']:
        if '__trial__' not in j['name']:
            continue
        block = j['name'].split('__', 1)[0]
        if block != 'k1542000' and deck_of(j['name']) not in WIDE:
            continue
        n = json.loads(json.dumps(j))
        n['name'] = j['name'].replace('__trial__', '__hs__')
        n['flags'] = dict(OLD_FLAGS)
        jobs.append(n)
    games = sum(j['games'] for j in jobs)
    assert games == 69000 + 6 * 2 * 1000, games
    cost = {}
    for line in (FROM / 'batch.out').read_text().splitlines():
        if ': played=' in line and '__old__' in line:
            d = deck_of(line.split(':', 1)[0])
            cost[d] = cost.get(d, 0) + int(line.rsplit('cpu=', 1)[1].split()[0])
    jobs.sort(key=lambda j: -cost[deck_of(j['name'])])
    flags = json.loads((FROM / 'meta.json').read_text())['flags']
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    workers = len(os.sched_getaffinity(0))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': BINARY_SHA,
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)), 'wide_decks': WIDE,
            'jobs': len(jobs), 'games': games, 'workers': workers, 'flags': flags}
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
    (SCRATCH / 'hasteseq.DONE').write_text(f'{rc}\n')
    assert rc == 0


if __name__ == '__main__':
    main()
