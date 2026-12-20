#!/usr/bin/env python3
"""Native-at-more-budget control for A's gains (2026-12-20). Question: is A's quality gain (S10 -201 / S10P -183 over seven
held-out blocks, almost all in AA, EDF, Elves, Bruna, Niv, Beasts) a mana-MODEL gain, or what native would also get if it
spent A's extra CPU on plain search budget? Native (A OFF, the old__ arm's exact job flags) on the six A-gain decks at
d5 b30 and d5 b40 over the same seven blocks as S10/S10P (1541000..1545000, 1550000, 1551000), plus an explicit d5 b20 arm on
1542000 that must equal the archived original digest-for-digest (identity of the explicit-settings route) and gives the
same-batch CPU baseline. Same binary, source and process env as S10P (A off, so the A flags are inert; S10P's old arm was
byte-identical to the archive under them). ONE pooled batch."""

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
OUT = SCRATCH / 'native-budget'
DECKS = ('AccomplishedAlchemist', 'EldraziDisplacerFlicker', 'Elves', 'Bruna', 'NivMizzetCombo', 'Beasts')
BUDGETS = (30, 40)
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
        if '__trial__' not in j['name'] or deck_of(j['name']) not in DECKS:
            continue
        block = j['name'].split('__', 1)[0]
        twin = old.get(j['name'].replace('__trial__', '__old__'))
        if twin is not None:
            assert twin['flags'] == OLD_FLAGS and twin['seed'] == j['seed'], twin['name']
        arms = [(b, f'nb{b}') for b in BUDGETS]
        if block == 'k1542000':
            arms.append((20, 'nb20'))
        for budget, tag in arms:
            n = json.loads(json.dumps(j))
            n['name'] = j['name'].replace('__trial__', f'__{tag}__')
            n['flags'] = dict(OLD_FLAGS)
            n['depth'] = 5
            n['budget_ms'] = budget
            n['ignore_play_profile'] = True
            jobs.append(n)
    per_block = {}
    for j in jobs:
        per_block[j['name'].split('__')[1]] = per_block.get(j['name'].split('__')[1], 0) + j['games']
    assert per_block == {'nb30': 42000, 'nb40': 42000, 'nb20': 6000}, per_block
    # Expensive first: S10P's own trial CPU per deck.
    cost = {}
    for line in (FROM / 'batch.out').read_text().splitlines():
        if ': played=' in line and ' cpu=' in line:
            d = deck_of(line.split(':', 1)[0])
            cost[d] = cost.get(d, 0) + int(line.rsplit('cpu=', 1)[1].split()[0])
    jobs.sort(key=lambda j: (-cost[deck_of(j['name'])] * (2 if '__nb40__' in j['name'] else 1)))
    assert len({j['name'] for j in jobs}) == len(jobs)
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
            'from_manifest_sha256': sha(FROM / 'manifest.json'), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'decks': DECKS, 'budgets': BUDGETS,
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
    (SCRATCH / 'native-budget.DONE').write_text(f'{rc}\n')
    assert rc == 0


if __name__ == '__main__':
    main()
