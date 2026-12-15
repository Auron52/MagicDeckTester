#!/usr/bin/env python3
"""Replay one full-population candidate A later/lost seed at depth 8, budget 0.

Usage: recover-full-later.py [--preflight] [--cap-gb N]
       [--population full-b24-1525000] DECK:SEED
The completed full population supplies the exact arm template and original
play-turn threshold. Each invocation writes one independent A-only job.
"""

import argparse
import copy
import datetime
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
POPULATIONS = {
    'full-b20-1524000': ('bpcomp1057dgfull1069', 1524000,
                          '8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7'),
    'full-b24-1525000': ('bpcomp1057dg-full-b24-1525000', 1525000,
                          'b02b63dc7dcb9ac20076032ec33404722ddbebb03e8a5fc82aadf8a63d99e8ef'),
    'full-b24-1526000': ('bpcomp1057dg-full-b24-1526000', 1526000,
                          'b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1'),
    'full-shipped-1532000': ('bpcomp1057dg-full-shipped-1532000', 1532000,
                             '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'),
    'full-shipped-1533000': ('bpcomp1057dg-full-shipped-1533000', 1533000,
                             '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103'),
    'full-shipped-1534000': ('bpcomp1057dg-full-shipped-1534000', 1534000,
                             '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'),
}
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def completed_deck_change(full, deck, seed, seed_base):
    """Allow an exact d8 replay once one deck finishes before the full batch."""
    games = {}
    for arm in ('old', 'trial'):
        rows = {}
        for chunk in range(100):
            name = f'{arm}__{deck}_fresh_c{chunk}'
            wins = full / 'wins' / (name + '.wins')
            units = full / 'wins' / (name + '.units')
            assert wins.exists() and units.exists(), f'incomplete {name}'
            win_lines = wins.read_text().splitlines()
            unit_lines = units.read_text().splitlines()
            assert len(win_lines) == len(unit_lines) == 10, name
            w = {int(parts[0]): int(parts[1]) for line in win_lines
                 if len(parts := line.split()) == 3}
            u = {int(parts[0]): int(parts[1]) for line in unit_lines
                 if len(parts := line.split()) == 2}
            expected = set(range(seed_base + 10 * chunk, seed_base + 10 * chunk + 10))
            assert set(w) == set(u) == expected, name
            assert not set(rows).intersection(w), name
            rows.update(w)
        assert set(rows) == set(range(seed_base, seed_base + 1000))
        games[arm] = rows
    old_wt, new_wt = games['old'][seed], games['trial'][seed]
    score = lambda wt: wt if wt > 0 else 9
    assert score(new_wt) > score(old_wt), f'{deck}:{seed} is not A-later/lost'
    return {'gi': seed, 'old_wt': old_wt, 'new_wt': new_wt,
            'kind': 'lost' if new_wt <= 0 < old_wt else 'later'}


def paired_seed_change(full, deck, seed, seed_base):
    """Verify the target chunk in both arms while other chunks still run."""
    chunk = (seed - seed_base) // 10
    play = {}
    for arm in ('old', 'trial'):
        name = f'{arm}__{deck}_fresh_c{chunk}'
        wins = (full / 'wins' / (name + '.wins')).read_text().splitlines()
        units = (full / 'wins' / (name + '.units')).read_text().splitlines()
        assert len(wins) == len(units) == 10, name
        w = {int(parts[0]): int(parts[1]) for line in wins
             if len(parts := line.split()) == 3}
        u = {int(parts[0]): int(parts[1]) for line in units
             if len(parts := line.split()) == 2}
        expected = set(range(seed_base + chunk * 10, seed_base + chunk * 10 + 10))
        assert set(w) == set(u) == expected, name
        play[arm] = w[seed]
    old_wt, new_wt = play['old'], play['trial']
    score = lambda wt: wt if wt > 0 else 9
    assert score(new_wt) > score(old_wt), f'{deck}:{seed} is not A-later/lost'
    return {'gi': seed, 'old_wt': old_wt, 'new_wt': new_wt,
            'kind': 'lost' if new_wt <= 0 < old_wt else 'later'}


def preflight(deck, seed, cap_gb, population, completed_deck, paired_seed):
    full_name, seed_base, manifest_sha = POPULATIONS[population]
    full = S8 / full_name
    assert 1 <= cap_gb <= 36
    assert sha256(BINARY) == BINARY_SHA
    source = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip()
    assert source == SOURCE_TREE
    assert sha256(full / 'manifest.json') == manifest_sha
    full_meta = json.loads((full / 'meta.json').read_text())
    if completed_deck or paired_seed:
        assert full_meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    else:
        assert full_meta['status'] == 'COMPLETE' and full_meta['engine_own_exit'] == 0
    assert full_meta['binary_sha256'] == BINARY_SHA and full_meta['source_tree'] == SOURCE_TREE
    assert full_meta['seed_base'] == seed_base and full_meta['games_per_arm'] == 1000
    assert seed_base <= seed < seed_base + 1000
    if completed_deck:
        change = completed_deck_change(full, deck, seed, seed_base)
    elif paired_seed:
        change = paired_seed_change(full, deck, seed, seed_base)
    else:
        result = json.loads((full / 'result.json').read_text())
        assert result['status'] == 'COMPLETE' and result['binary_sha256'] == BINARY_SHA
        assert deck in result['decks']
        changes = [c for c in result['decks'][deck]['changes'] if c['gi'] == seed and c['kind'] in ('later', 'lost')]
        assert len(changes) == 1, f'{deck}:{seed} is not a later/lost A game'
        change = changes[0]
    job = next(j for j in json.loads((full / 'manifest.json').read_text())['jobs']
               if j['name'] == f'trial__{deck}_fresh_c{(seed - seed_base) // 10}')
    assert job['seed'] <= seed < job['seed'] + job['games']
    job = copy.deepcopy(job)
    job.update(name=f'trial__{deck}_{seed}_d8b0', games=1, seed=seed,
               game_index=seed, depth=8, budget_ms=0, ignore_play_profile=True)
    dest = S8 / f'{full_name}-recover-{deck}-{seed}-cap{cap_gb}'
    assert not dest.exists(), f'output exists: {dest}'
    meminfo = Path('/proc/meminfo').read_text()
    available_gb = int(next(line.split()[1] for line in meminfo.splitlines()
                            if line.startswith('MemAvailable:'))) / 1048576
    assert available_gb >= cap_gb + 4, f'insufficient memory headroom: {available_gb:.2f} GiB available'
    return change, job, dest, available_gb, manifest_sha


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--preflight', action='store_true')
    p.add_argument('--cap-gb', type=int, default=36,
                   help='one-worker RSS cap in GiB (default 36; smaller retries use a distinct output path)')
    p.add_argument('--population', choices=POPULATIONS, default='full-b20-1524000')
    interim = p.add_mutually_exclusive_group()
    interim.add_argument('--completed-deck', action='store_true',
                         help='verify all paired rows for this deck before the whole population is analyzed')
    interim.add_argument('--paired-seed', action='store_true',
                         help='verify the target chunk in both arms before the whole population is analyzed')
    p.add_argument('target', help='deck:seed, using the deck key in result.json')
    a = p.parse_args()
    deck, seed_text = a.target.rsplit(':', 1)
    seed = int(seed_text)
    change, job, dest, available_gb, manifest_sha = preflight(deck, seed, a.cap_gb,
                                                              a.population, a.completed_deck,
                                                              a.paired_seed)
    print(json.dumps({'target': a.target, 'play_old_wt': change['old_wt'],
                      'play_A_wt': change['new_wt'], 'output': str(dest),
                      'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
                      'cap_gb': a.cap_gb, 'mem_available_gb': available_gb}), flush=True)
    if a.preflight:
        return

    dest.mkdir(exist_ok=False)
    (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'target': a.target,
            'binary': str(BINARY), 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'full_manifest_sha256': manifest_sha,
            'preflight_completed_deck': a.completed_deck,
            'preflight_paired_seed': a.paired_seed,
            'play_old_wt': change['old_wt'], 'play_A_wt': change['new_wt'],
            'workers': 1, 'rss_cap_gb': a.cap_gb,
            'preflight_mem_available_gb': available_gb,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'scope': 'comparison-only candidate A depth-8/unlimited later-game recovery'}
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ)
    for key in list(env):
        if key.startswith('MTG_'):
            env.pop(key)
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(a.cap_gb), '--',
           str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(dest / 'wins'), '--game-trace-dir', str(dest / 'traces')]
    with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
        rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=out, stderr=err)
    win = dest / 'wins' / (job['name'] + '.wins')
    units = dest / 'wins' / (job['name'] + '.units')
    assert win.exists() == units.exists(), 'partial win/unit pair'
    replay = None
    if win.exists():
        w, u = win.read_text().split(), units.read_text().split()
        assert int(w[0]) == int(u[0]) == seed
        replay = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    meta.update(status='COMPLETE' if rc == 0 and replay is not None else 'FAILED',
                engine_own_exit=rc, result=replay,
                recovered=(replay['wt'] > 0 and replay['wt'] <= change['old_wt']) if replay else None,
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', (dest / 'batch.err').read_text())),
                completed_utc=utcnow())
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'result': replay, 'recovered': meta['recovered']}), flush=True)


if __name__ == '__main__':
    main()
