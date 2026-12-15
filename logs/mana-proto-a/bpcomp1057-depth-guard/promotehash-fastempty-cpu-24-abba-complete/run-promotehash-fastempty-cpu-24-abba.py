#!/usr/bin/env python3
"""24-worker ABBA CPU replay of the isolated fast-empty promotion variant.

Run only after the 138,000-game same-seed identity archive is complete. This
focused five-deck sample measures the index's incremental CPU cost under a
stable 24-worker configuration. It is not an all-deck cost estimate or
another held-out quality population. Launch when no large engine is active.
"""

import datetime
import fcntl
import gzip
import hashlib
import json
import os
import re
import subprocess
from collections import Counter
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
FIXED_WT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
VARIANT_WT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-promotehash-fastempty')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SOURCE = BASE / 'full-shipped-1532000-complete/manifest.json'
IDENTITY = BASE / 'promotehash-full-shipped-1532000-complete/identity.json'
PUBLISHED = BASE / 'full-shipped-1532000-complete/all-games.json.gz'
OUT = S8 / 'promotehash-fastempty-cpu-24-abba-1532000'
SIXTH = S8 / 'bpcomp1057dg-full-shipped-1534000'
SIXTH_ENGINE_PID = 1047055
BINARIES = {
    'fixed': (S8 / 'bpcomp1057/mtg-bpc1-dg',
              'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'),
    'variant': (VARIANT_WT / 'build/Release/mtg',
                '85edd4f200c7371edcc321e7ef2fc0f0d8016f931a416ec7b5558bb3f611439c'),
}
SOURCE_SHA = '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'
FIXED_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
VARIANT_TREE = '36a31877593f0a812c37a1d69d38903a914b9dba'
DECKS = {'EldraziDisplacerFlicker', 'Gods', 'UnpredictableCyclone',
         'AccomplishedAlchemist', 'Snow'}
ORDER = ('fixed1', 'variant1', 'variant2', 'fixed2')
CPU_CORES = set(range(4, 28))
WORKERS = len(CPU_CORES)
RSS_CAP_GB = 12
BIG_LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
ENGINE_FLAGS = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
                'MTG_DUMP_UNITS': '1', 'MTG_FD_ORACLE': '1'}
JOB_RE = re.compile(r'(old|trial)__(.+)_fresh_c(\d+)')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def source_tree(worktree):
    return subprocess.check_output(['git', 'rev-parse', 'HEAD:src'],
                                   cwd=worktree, text=True).strip()


def background_pids():
    found = {}
    for pid in (836550, 857130):
        try:
            found[str(pid)] = Path(f'/proc/{pid}/cmdline').read_bytes().replace(b'\0', b' ').decode()
        except FileNotFoundError:
            pass
    return found


def available_gib():
    row = next(line.split() for line in Path('/proc/meminfo').read_text().splitlines()
               if line.startswith('MemAvailable:'))
    assert row[2] == 'kB'
    return int(row[1]) / (1024 ** 2)


def sixth_complete():
    meta = json.loads((SIXTH / 'meta.json').read_text())
    result = json.loads((SIXTH / 'result.json').read_text())
    assert meta['status'] == result['status'] == 'COMPLETE'
    assert meta['engine_own_exit'] == 0
    assert meta['jobs'] == 13800 and meta['games'] == 138000
    assert result['games_per_arm'] == 1000 and len(result['decks']) == 69
    try:
        stat = Path(f'/proc/{SIXTH_ENGINE_PID}/stat').read_text()
    except FileNotFoundError:
        pass
    else:
        assert stat.split(') ', 1)[1][0] == 'Z', 'sixth big engine is still live'


def preflight():
    assert not OUT.exists(), OUT
    assert os.sched_getaffinity(0) == CPU_CORES, 'launch with taskset -c 4-27'
    sixth_complete()
    assert available_gib() >= RSS_CAP_GB + 2, 'insufficient available memory'
    assert sha256(SOURCE) == SOURCE_SHA
    assert source_tree(FIXED_WT) == FIXED_TREE
    assert source_tree(VARIANT_WT) == VARIANT_TREE
    for worktree in (FIXED_WT, VARIANT_WT):
        assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'],
                                           cwd=worktree).strip()
    for binary, expected in BINARIES.values():
        assert sha256(binary) == expected, binary
    identity = json.loads(IDENTITY.read_text())
    assert identity['game_rows_checked'] == 138000
    assert identity['mismatched_games'] == 0 and identity['mismatched_fields'] == {}
    assert identity['forecast_divergences_missing'] == []
    assert identity['forecast_divergences_added'] == []
    original = json.loads(SOURCE.read_text())
    selected = []
    counts = Counter()
    for job in original['jobs']:
        match = JOB_RE.fullmatch(job['name'])
        assert match, job['name']
        arm, deck, chunk = match.groups()
        if deck in DECKS and int(chunk) < 8:
            assert job['games'] == 10
            selected.append(job)
            counts[(deck, arm)] += 1
    assert set(counts) == {(deck, arm) for deck in DECKS for arm in ('old', 'trial')}
    assert set(counts.values()) == {8}
    assert len(selected) == 80 and sum(j['games'] for j in selected) == 800
    with gzip.open(PUBLISHED, 'rt') as stream:
        published = json.load(stream)
    return {'same_seed_inflight': 0, 'jobs': selected}, published


def collect_run(folder, jobs, published):
    rows = {}
    for line in (folder / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in rows
            rows[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(rows) == {job['name'] for job in jobs}
    for job in jobs:
        name = job['name']
        arm, deck, _ = JOB_RE.fullmatch(name).groups()
        wins = folder / 'wins' / (name + '.wins')
        units = folder / 'wins' / (name + '.units')
        wlines, ulines = wins.read_text().splitlines(), units.read_text().splitlines()
        assert len(wlines) == len(ulines) == rows[name]['games'] == job['games'] == 10
        unit_sum = 0
        for wline, uline in zip(wlines, ulines):
            seed, wt, digest = wline.split()
            unit_seed, unit = uline.split()
            assert seed == unit_seed
            old = published[deck][arm][seed]
            assert (int(wt), digest, int(unit)) == (old['wt'], old['digest'], old['units'])
            unit_sum += int(unit)
        assert unit_sum == rows[name]['units']
        rows[name]['wins_sha256'] = sha256(wins)
        rows[name]['units_sha256'] = sha256(units)
    return rows


def main():
    big_lock = BIG_LOCK.open('a+')
    fcntl.flock(big_lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    manifest, published = preflight()
    OUT.mkdir(exist_ok=False)
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'order': ORDER,
            'cpu_affinity': sorted(CPU_CORES), 'workers_per_pass': WORKERS,
            'rss_cap_gb': RSS_CAP_GB, 'available_gib_at_start': available_gib(),
            'jobs_per_pass': 80, 'games_per_pass': 800,
            'engine_flags': ENGINE_FLAGS,
            'decks': sorted(DECKS), 'source_manifest_sha256': SOURCE_SHA,
            'identity_archive_sha256': sha256(IDENTITY),
            'runner_sha256': sha256(Path(__file__)),
            'binary_sha256': {key: item[1] for key, item in BINARIES.items()},
            'background_pids_at_start': background_pids(),
            'runs': {}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    try:
        for label in ORDER:
            arm = re.sub(r'\d+$', '', label)
            binary = BINARIES[arm][0]
            folder = OUT / label
            folder.mkdir()
            env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
            env.update(ENGINE_FLAGS)
            env['MTG_RSS_CAP_GB'] = str(RSS_CAP_GB)
            run_started = utcnow()
            run_background = background_pids()
            run_available = available_gib()
            cmd = [str(binary), '--batch', str(OUT / 'manifest.json'), '--threads', str(WORKERS),
                   '--game-log-dir', str(folder / 'wins')]
            with (folder / 'batch.out').open('w') as stdout, (folder / 'batch.err').open('w') as stderr:
                rc = subprocess.call(cmd, cwd=MAIN, env=env, stdout=stdout, stderr=stderr)
            assert rc == 0, (label, rc)
            rows = collect_run(folder, manifest['jobs'], published)
            cpu = {which: sum(row['cpu_ms'] for name, row in rows.items()
                              if name.startswith(which + '__')) for which in ('old', 'trial')}
            meta['runs'][label] = {'engine_exit': rc, 'started_utc': run_started,
                                   'completed_utc': utcnow(),
                                   'background_pids_at_start': run_background,
                                   'available_gib_at_start': run_available,
                                   'cpu_ms': cpu, 'total_cpu_ms': sum(cpu.values()), 'rows': rows}
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        baseline = meta['runs']['fixed1']['rows']
        for run in meta['runs'].values():
            for name, row in run['rows'].items():
                assert row['wins_sha256'] == baseline[name]['wins_sha256']
                assert row['units_sha256'] == baseline[name]['units_sha256']
        totals = {label: run['total_cpu_ms'] for label, run in meta['runs'].items()}
        ratio = ((totals['variant1'] * totals['variant2']) /
                 (totals['fixed1'] * totals['fixed2'])) ** 0.5
        meta.update(status='COMPLETE', completed_utc=utcnow(),
                    result={'pass_cpu_ms': totals, 'variant_fixed_abba_ratio': ratio,
                            'fixed_repeat_ratio': totals['fixed2'] / totals['fixed1'],
                            'variant_repeat_ratio': totals['variant2'] / totals['variant1']})
    except BaseException as error:
        meta.update(status='FAILED', completed_utc=utcnow(), error=repr(error))
        raise
    finally:
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps(meta['result']), flush=True)


if __name__ == '__main__':
    main()
