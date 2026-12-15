#!/usr/bin/env python3
"""Replay every A turn-change from six held-out populations with the gate diagnostic."""

import gzip
import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'apex-gate-all-changed-20261215'
BINARY = ROOT / 'build/PGO/mtg'
SOURCE_COMMIT = '79781f7d26e23225c845f3729208a4f258a41cf2'
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
POPULATIONS = [
    ARCHIVE / 'full-complete',
    ARCHIVE / 'full-b24-1525000-complete',
    ARCHIVE / 'full-b24-1526000-complete',
    ARCHIVE / 'full-shipped-1532000-complete',
    ARCHIVE / 'full-shipped-1533000-complete',
    ARCHIVE / 'full-shipped-1534000-complete',
]
ARMS = {
    'a_default': {},
    'a_gate_apex': {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '0',
                    'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'},
}


def selected_jobs():
    jobs, expected = [], {}
    for population in POPULATIONS:
        games = json.load(gzip.open(population / 'all-games.json.gz', 'rt'))
        manifest = json.loads((population / 'manifest.json').read_text())
        templates = {(job['name'].split('_fresh_c')[0].removeprefix('trial__'), job['seed']): job
                     for job in manifest['jobs'] if job['name'].startswith('trial__')}
        for deck, arms in games.items():
            for seed_text, old in arms['old'].items():
                trial = arms['trial'][seed_text]
                if trial['wt'] == old['wt']:
                    continue
                seed = int(seed_text)
                template = templates[(deck, seed - seed % 10)]
                job = dict(template)
                job.update(name='trial__' + deck + '_' + seed_text, games=1,
                           seed=seed, game_index=seed)
                jobs.append(job)
                expected[job['name']] = {'old': old, 'trial': trial,
                                         'population': population.name}
    assert len(jobs) == 210, len(jobs)
    return jobs, expected


def main():
    assert not OUT.exists(), OUT
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    assert commit == SOURCE_COMMIT
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == tree
    jobs, expected = selected_jobs()
    OUT.mkdir(parents=True)
    meta = {'source_commit': commit, 'source_tree': tree,
            'binary_sha256': hashlib.sha256(BINARY.read_bytes()).hexdigest(),
            'expected': expected, 'arms': {}}
    for arm, extra_flags in ARMS.items():
        dest = OUT / arm
        dest.mkdir()
        arm_jobs = [dict(job, name=arm + job['name'].removeprefix('trial')) for job in jobs]
        (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': arm_jobs}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1', MTG_RSS_CAP_GB='30')
        env.update(extra_flags)
        command = [str(BINARY), '--batch', str(dest / 'manifest.json'),
                   '--threads', str(len(os.sched_getaffinity(0))),
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
        rows = {}
        for job in arm_jobs:
            name = job['name']
            wins = (dest / 'wins' / (name + '.wins')).read_text().split()
            units = (dest / 'wins' / (name + '.units')).read_text().split()
            rows[name] = {'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
        stderr = (dest / 'batch.err').read_text()
        result = {'exit': rc, 'flags': {key: value for key, value in env.items() if key.startswith('MTG_')},
                  'rows': rows, 'fd_count': stderr.count('[fd-diverge]')}
        meta['arms'][arm] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        by_deck = {}
        for key, row in rows.items():
            canonical = 'trial' + key.removeprefix(arm)
            prior = expected[canonical]
            deck = canonical.rsplit('_', 1)[0].removeprefix('trial__')
            old_wt = prior['old']['wt']
            by_deck.setdefault(deck, [0, 0, 0])
            by_deck[deck][0] += row['win_turn'] < old_wt
            by_deck[deck][1] += row['win_turn'] > old_wt
            by_deck[deck][2] += row['win_turn'] == old_wt
        print(arm, 'exit', rc, 'FD', result['fd_count'], 'earlier/later/tie',
              [sum(v[i] for v in by_deck.values()) for i in range(3)], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
