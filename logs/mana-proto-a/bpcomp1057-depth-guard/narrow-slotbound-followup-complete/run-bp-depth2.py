#!/usr/bin/env python3
"""MTG_BP_DEPTH=2 screen, native (A OFF) at default play settings (2026-12-21). Question for the USER-owned AA setting:
does a second breakpoint ply recover AA's lifegain-grows-Alchemist family (L1, 14 A-earlier games) without A, what does
it do to every other deck, and at what CPU/units? MTG_BP_DEPTH is a process-wide static, so this is its own process;
the control is the archived A-off arm (references() in check-pooled-v2.py: per-game turn/digest/units, same binary for
1542000). Jobs: the S10P old__ arm on 1542000 (all 69 decks) + AA's trial jobs on the six other blocks with the old flags.
Same binary, source and process env as S10P except MTG_BP_DEPTH=2. ONE pooled batch."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FROM = SCRATCH / 's10-priced-p100-pooled'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SCRATCH / 'inner/mtg.inner10'
BINARY_SHA = '043d80b25e455cfd74782ac946d490a276f0f90d4dec69fc2d326113771c10d9'
TREE = '59f53dff3056fa5e5df73821336bce9a50441239'
OUT = SCRATCH / 'bp-depth2'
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
    src = json.loads((FROM / 'manifest.json').read_text())['jobs']
    old = {j['name']: j for j in src if '__old__' in j['name']}
    jobs = []
    for j in src:
        block = j['name'].split('__', 1)[0]
        deck = deck_of(j['name'])
        if '__old__' in j['name'] and block == 'k1542000':
            assert j['flags'] == OLD_FLAGS
        elif '__trial__' in j['name'] and deck == 'AccomplishedAlchemist' and block != 'k1542000':
            pass
        else:
            continue
        n = json.loads(json.dumps(j))
        n['name'] = j['name'].replace('__trial__', '__bp2__').replace('__old__', '__bp2__')
        n['flags'] = dict(OLD_FLAGS)
        jobs.append(n)
    games = {}
    for j in jobs:
        k = 'AA' if deck_of(j['name']) == 'AccomplishedAlchemist' else 'other'
        games[k] = games.get(k, 0) + j['games']
    assert games == {'AA': 7000, 'other': 68000}, games
    # Expensive first: S10P's own trial CPU per deck.
    cost = {}
    for line in (FROM / 'batch.out').read_text().splitlines():
        if ': played=' in line and ' cpu=' in line:
            d = deck_of(line.split(':', 1)[0])
            cost[d] = cost.get(d, 0) + int(line.rsplit('cpu=', 1)[1].split()[0])
    jobs.sort(key=lambda j: -cost[deck_of(j['name'])])
    assert len({j['name'] for j in jobs}) == len(jobs)
    flags = json.loads((FROM / 'meta.json').read_text())['flags']
    assert flags['MTG_BP_DEPTH'] == '1'
    flags['MTG_BP_DEPTH'] = '2'
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    workers = len(os.sched_getaffinity(0))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': BINARY_SHA,
            'from_manifest_sha256': sha(FROM / 'manifest.json'), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)),
            'jobs': len(jobs), 'games': sum(j['games'] for j in jobs), 'workers': workers, 'flags': flags}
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
    (SCRATCH / 'bp-depth2.DONE').write_text(f'{rc}\n')
    assert rc == 0


if __name__ == '__main__':
    main()
