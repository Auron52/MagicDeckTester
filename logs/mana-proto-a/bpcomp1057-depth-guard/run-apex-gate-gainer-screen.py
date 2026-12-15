#!/usr/bin/env python3
"""Check whether the Dragonstorm gate diagnostic retains other decks' A gains."""

import gzip
import hashlib
import json
import os
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-pass-trace')
MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'apex-gate-gainer-screen-20261215'
BINARY = ROOT / 'build/Release/mtg'
SOURCE_COMMIT = '79781f7d26e23225c845f3729208a4f258a41cf2'
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SEEDS = {
    'Elves': [1524003, 1532156],
    'AccomplishedAlchemist': [1524567, 1532092],
    'EldraziDisplacerFlicker': [1524375, 1532988],
    'Bruna': [1525724, 1534126],
}
POPULATIONS = {
    1524: ARCHIVE / 'full-complete',
    1525: ARCHIVE / 'full-b24-1525000-complete',
    1532: ARCHIVE / 'full-shipped-1532000-complete',
    1534: ARCHIVE / 'full-shipped-1534000-complete',
}
ARMS = {
    'a_default': {},
    'a_gate_apex': {'MTG_AUGMENT_WIDEN_SUSPEND_GATE': '0',
                    'MTG_SEL_GATE_APEX_FLOAT_EXEMPT': '1'},
}


def source_job(deck, seed):
    population = POPULATIONS[seed // 1000]
    games = json.load(gzip.open(population / 'all-games.json.gz', 'rt'))
    assert games[deck]['trial'][str(seed)]['wt'] < games[deck]['old'][str(seed)]['wt']
    manifest = json.loads((population / 'manifest.json').read_text())
    return next(job for job in manifest['jobs'] if job['name'].startswith('trial__' + deck + '_')
                and job['seed'] <= seed < job['seed'] + job['games'])


def main():
    assert not OUT.exists(), OUT
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    assert commit == SOURCE_COMMIT
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    OUT.mkdir(parents=True)
    meta = {'source_commit': commit, 'source_tree': tree,
            'binary_sha256': hashlib.sha256(BINARY.read_bytes()).hexdigest(),
            'selected_seeds': SEEDS, 'arms': {}}
    for arm, extra_flags in ARMS.items():
        dest = OUT / arm
        dest.mkdir()
        jobs = []
        for deck, seeds in SEEDS.items():
            for seed in seeds:
                job = dict(source_job(deck, seed))
                job.update(name=arm + '__' + deck + '_' + str(seed), games=1,
                           seed=seed, game_index=seed)
                jobs.append(job)
        (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
        env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
        env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
                   MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1')
        env.update(extra_flags)
        command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '4', '--',
                   str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
                   '--game-log-dir', str(dest / 'wins')]
        with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
            rc = subprocess.call(command, cwd=ROOT, env=env, stdout=stdout, stderr=stderr)
        rows = {}
        for job in jobs:
            name = job['name']
            wins = (dest / 'wins' / (name + '.wins')).read_text().split()
            units = (dest / 'wins' / (name + '.units')).read_text().split()
            rows[name] = {'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
        stderr = (dest / 'batch.err').read_text()
        result = {'exit': rc, 'flags': {key: value for key, value in env.items() if key.startswith('MTG_')},
                  'rows': rows, 'fd_count': stderr.count('[fd-diverge]')}
        meta['arms'][arm] = result
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(arm, rows, 'FD', result['fd_count'], flush=True)
        if rc != 0:
            raise SystemExit(rc)
    print(OUT, flush=True)


if __name__ == '__main__':
    main()
