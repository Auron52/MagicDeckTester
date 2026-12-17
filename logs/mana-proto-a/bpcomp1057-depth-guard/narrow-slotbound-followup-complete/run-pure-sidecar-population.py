#!/usr/bin/env python3
"""Quality and same-binary cost comparison of the read-only compound sidecar probe.

Arms: sidecar (A + probe), off (A, probe switches 0), original (the published old__ jobs).
All arms use one binary (BINARY env: PGO by default, Release with PS_RELEASE=1)."""

import argparse
import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-pure-sidecar-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
RELEASE = os.environ.get('PS_RELEASE') == '1'
BINARY = SOURCE / ('build/Release/mtg' if RELEASE else 'build/PGO/mtg')
TREE = '297994f3ac5cb22796badb9dc96674bd1960f3dd'
COHORTS = {
    'published': ('full-alpha-bloom-1541000-complete', 6900, 69000),
    'heldout': ('bp-wave-balanced-positive-fresh1542000-complete', 13800, 138000),
}


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def available_gib():
    row = next(line.split() for line in Path('/proc/meminfo').read_text().splitlines()
               if line.startswith('MemAvailable:'))
    return int(row[1]) / (1024 ** 2)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('cohort', choices=COHORTS)
    parser.add_argument('arm', choices=('off', 'sidecar', 'original'))
    args = parser.parse_args()
    archive, job_count, game_count = COHORTS[args.cohort]
    source = ROOT / archive
    out = SCRATCH / f'pure-sidecar-{args.cohort}-{args.arm}' 
    assert not out.exists(), out
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip()
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    if not RELEASE:
        assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
        assert (SOURCE / 'build/PGO/TRAINED_ON').read_text().strip() == 'suite'
    assert available_gib() >= 32
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs = json.loads((source / 'manifest.json').read_text())['jobs']
    prefix = 'old__' if args.arm == 'original' else 'trial__'
    if args.cohort == 'published':
        jobs = [job for job in jobs if job['name'].startswith(prefix)]
    else:
        assert args.arm != 'original', 'the held-out manifest already pairs old__ and trial__ jobs'
    assert len(jobs) == job_count
    assert sum(job['games'] for job in jobs) == game_count
    assert len({job['deck'] for job in jobs}) == 69
    workers = len(os.sched_getaffinity(0))
    assert workers >= 2
    out.mkdir(parents=True)
    manifest = out / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = json.loads((ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json').read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='30', MTG_BP_DEPTH='1', MTG_BP_DEPTH_ONLY_TURN='0',
                 MTG_MANA_WAVE_TAIL='0', MTG_MANA_WAVE_CADENCE='0',
                 MTG_MANA_COMPOUND_EARLY='1' if args.arm == 'sidecar' else '0',
                 MTG_MANA_COMPOUND_SIDECAR='1' if args.arm == 'sidecar' else '0',
                 MTG_MANA_COMPOUND_NOW_ONLY='1' if args.arm == 'sidecar' else '0',
                 MTG_MANA_WAVE_BURST='16', MTG_MANA_WAVE_EARLY_PCT='1',
                 MTG_BP_WAVE_RESERVE_PCT='10', MTG_BP_WAVE_RESERVE_MAX_TURN='0',
                 MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='1',
                 MTG_BP_WAVE_RESERVE_MAX_SLOTS='4')
    env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': commit,
            'source_tree': TREE, 'binary_sha256': sha(BINARY), 'binary': str(BINARY), 'pgo_trained_on': None if RELEASE else 'suite',
            'source_manifest_sha256': sha(source / 'manifest.json'),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'cohort': args.cohort, 'arm': args.arm, 'jobs': job_count, 'games': game_count,
            'decks': 69, 'workers': workers, 'affinity': sorted(os.sched_getaffinity(0)),
            'rss_cap_gb': 30, 'available_gib_at_start': available_gib(), 'flags': flags}
    if args.cohort == 'published':
        meta['published_all_games_sha256'] = sha(source / 'all-games.json.gz')
    (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (out / 'batch.out').open('w') as stdout, (out / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                 '--game-log-dir', str(out / 'wins')], cwd=SOURCE,
                                env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = proc.pid
        (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, 'workers', workers, 'cohort', args.cohort, flush=True)
        rc = proc.wait()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    meta['finished_utc'] = now()
    (out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
