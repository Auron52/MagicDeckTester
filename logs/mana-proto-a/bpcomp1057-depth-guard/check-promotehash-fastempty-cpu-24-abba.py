#!/usr/bin/env python3
"""Verify and archive the terminal 24-worker fast-empty ABBA replay."""

import gzip
import hashlib
import json
import math
import re
import shutil
import subprocess
import tarfile
from collections import Counter
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
FIXED_WT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
VARIANT_WT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-promotehash-fastempty')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
SOURCE = S8 / 'promotehash-fastempty-cpu-24-abba-1532000'
DEST = BASE / 'promotehash-fastempty-cpu-24-abba-complete'
FIXED_MANIFEST = BASE / 'full-shipped-1532000-complete/manifest.json'
FIXED_GAMES = BASE / 'full-shipped-1532000-complete/all-games.json.gz'
IDENTITY = BASE / 'promotehash-full-shipped-1532000-complete/identity.json'
RUNNER = BASE / 'run-promotehash-fastempty-cpu-24-abba.py'
ORDER = ('fixed1', 'variant1', 'variant2', 'fixed2')
DECKS = {'EldraziDisplacerFlicker', 'Gods', 'UnpredictableCyclone',
         'AccomplishedAlchemist', 'Snow'}
FLAGS = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
         'MTG_DUMP_UNITS': '1', 'MTG_FD_ORACLE': '1'}
BINARIES = {
    'fixed': (S8 / 'bpcomp1057/mtg-bpc1-dg',
              'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'),
    'variant': (VARIANT_WT / 'build/Release/mtg',
                '85edd4f200c7371edcc321e7ef2fc0f0d8016f931a416ec7b5558bb3f611439c'),
}
MANIFEST_SHA = '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'
TREE_FIXED = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
TREE_VARIANT = '36a31877593f0a812c37a1d69d38903a914b9dba'
JOB_RE = re.compile(r'(old|trial)__(.+)_fresh_c(\d+)')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def git_tree(worktree):
    return subprocess.check_output(['git', 'rev-parse', 'HEAD:src'],
                                   cwd=worktree, text=True).strip()


def game_rows(path, width):
    rows = {}
    for line in path.read_text().splitlines():
        row = line.split()
        assert len(row) == width, (path, line)
        seed = int(row[0])
        assert seed not in rows
        rows[seed] = row[1:]
    return rows


def batch_rows(path):
    rows = {}
    for line in path.read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in rows
            rows[name] = (int(games), int(units), int(cpu))
    return rows


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE', 'CPU replay is still running or failed'
    assert tuple(meta['order']) == ORDER and set(meta['runs']) == set(ORDER)
    assert meta['jobs_per_pass'] == 80 and meta['games_per_pass'] == 800
    assert meta['cpu_affinity'] == list(range(4, 28)) and meta['engine_flags'] == FLAGS
    assert meta['workers_per_pass'] == 24 and meta['rss_cap_gb'] == 12
    assert meta['available_gib_at_start'] >= 14
    assert meta['background_pids_at_start'] == {}
    assert set(meta['decks']) == DECKS
    assert meta['source_manifest_sha256'] == sha256(FIXED_MANIFEST) == MANIFEST_SHA
    assert meta['identity_archive_sha256'] == sha256(IDENTITY)
    assert meta['runner_sha256'] == sha256(RUNNER)
    identity = json.loads(IDENTITY.read_text())
    assert identity['game_rows_checked'] == 138000 and identity['mismatched_games'] == 0
    assert identity['forecast_divergences_missing'] == identity['forecast_divergences_added'] == []
    assert meta['binary_sha256'] == {arm: pair[1] for arm, pair in BINARIES.items()}
    assert git_tree(FIXED_WT) == TREE_FIXED and git_tree(VARIANT_WT) == TREE_VARIANT
    for binary, expected in BINARIES.values():
        assert sha256(binary) == expected

    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    full = json.loads(FIXED_MANIFEST.read_text())
    chosen = []
    counts = Counter()
    for job in full['jobs']:
        match = JOB_RE.fullmatch(job['name'])
        assert match, job['name']
        arm, deck, chunk = match.groups()
        if deck in DECKS and int(chunk) < 8:
            chosen.append(job)
            counts[(deck, arm)] += 1
    assert set(counts) == {(deck, arm) for deck in DECKS for arm in ('old', 'trial')}
    assert set(counts.values()) == {8}
    assert manifest == {'same_seed_inflight': 0, 'jobs': chosen}
    assert len(chosen) == 80 and sum(job['games'] for job in chosen) == 800
    with gzip.open(FIXED_GAMES, 'rt') as stream:
        published = json.load(stream)

    totals = {}
    deck_cpu = {deck: {arm: {'fixed': 0, 'variant': 0}
                       for arm in ('old', 'trial')} for deck in DECKS}
    first_hashes = {}
    fd_baseline = None
    for label in ORDER:
        group = re.sub(r'\d+$', '', label)
        run = meta['runs'][label]
        folder = SOURCE / label
        assert run['engine_exit'] == 0 and set(run['rows']) == {job['name'] for job in chosen}
        summaries = batch_rows(folder / 'batch.out')
        assert set(summaries) == set(run['rows'])
        fd = sorted(line for line in (folder / 'batch.err').read_text().splitlines()
                    if '[fd-diverge]' in line)
        if fd_baseline is None:
            fd_baseline = fd
        else:
            assert fd == fd_baseline, f'{label}: forecast divergence changed'
        cpu_total = 0
        arm_cpu = {'old': 0, 'trial': 0}
        for job in chosen:
            name = job['name']
            arm, deck, _ = JOB_RE.fullmatch(name).groups()
            row = run['rows'][name]
            wins = folder / 'wins' / (name + '.wins')
            units = folder / 'wins' / (name + '.units')
            assert sha256(wins) == row['wins_sha256']
            assert sha256(units) == row['units_sha256']
            if label == 'fixed1':
                first_hashes[name] = (row['wins_sha256'], row['units_sha256'])
            else:
                assert (row['wins_sha256'], row['units_sha256']) == first_hashes[name]
            w, u = game_rows(wins, 3), game_rows(units, 2)
            assert set(w) == set(u) == set(range(job['seed'], job['seed'] + job['games']))
            assert row['games'] == job['games'] == 10
            assert row['units'] == sum(int(fields[0]) for fields in u.values())
            assert summaries[name] == (row['games'], row['units'], row['cpu_ms'])
            for seed, fields in w.items():
                expected = published[deck][arm][str(seed)]
                assert (int(fields[0]), fields[1], int(u[seed][0])) == (
                    expected['wt'], expected['digest'], expected['units'])
            cpu_total += row['cpu_ms']
            arm_cpu[arm] += row['cpu_ms']
            deck_cpu[deck][arm][group] += row['cpu_ms']
        assert run['total_cpu_ms'] == cpu_total == sum(run['cpu_ms'].values())
        assert run['cpu_ms'] == arm_cpu
        totals[label] = cpu_total
    ratio = math.sqrt(totals['variant1'] * totals['variant2'] /
                      (totals['fixed1'] * totals['fixed2']))
    arm_totals = {group: {arm: sum(run['cpu_ms'][arm] for label, run in meta['runs'].items()
                                   if label.startswith(group))
                          for arm in ('old', 'trial')}
                  for group in ('fixed', 'variant')}
    extra_a_cpu = {group: values['trial'] - values['old']
                   for group, values in arm_totals.items()}
    result = meta['result']
    assert result['pass_cpu_ms'] == totals
    assert math.isclose(result['variant_fixed_abba_ratio'], ratio, rel_tol=1e-12)
    assert math.isclose(result['fixed_repeat_ratio'], totals['fixed2'] / totals['fixed1'], rel_tol=1e-12)
    assert math.isclose(result['variant_repeat_ratio'], totals['variant2'] / totals['variant1'], rel_tol=1e-12)
    run_conditions = {}
    for label in ORDER:
        run = meta['runs'][label]
        assert run['started_utc'] < run['completed_utc']
        assert run['available_gib_at_start'] >= 0
        assert run['background_pids_at_start'] == {}
        run_conditions[label] = {key: run[key] for key in (
            'started_utc', 'completed_utc', 'available_gib_at_start',
            'background_pids_at_start')}
    assert [run_conditions[label]['started_utc'] for label in ORDER] == sorted(
        run_conditions[label]['started_utc'] for label in ORDER)
    report = {'status': 'COMPLETE', 'scope': 'five highest extra-A-CPU decks, eight ten-game chunks per arm',
              'games_per_pass': 800, 'pass_cpu_ms': totals,
              'variant_fixed_abba_ratio': ratio,
              'matched_worker_configuration': True,
              'run_conditions': run_conditions,
              'fixed_repeat_ratio': result['fixed_repeat_ratio'],
              'variant_repeat_ratio': result['variant_repeat_ratio'],
              'per_deck_cpu_ms_two_passes': deck_cpu,
              'arm_cpu_ms_two_passes': arm_totals,
              'extra_a_cpu_ms_two_passes': extra_a_cpu,
              'forecast_divergence_lines_per_pass': len(fd_baseline)}

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json'):
        shutil.copy2(SOURCE / name, stage / name)
    shutil.copy2(RUNNER, stage / 'run-promotehash-fastempty-cpu-24-abba.py')
    (stage / 'result.json').write_text(json.dumps(report, indent=2) + '\n')
    with tarfile.open(stage / 'runs.tar.gz', 'w:gz') as archive:
        for label in ORDER:
            for path in sorted((SOURCE / label).rglob('*')):
                if path.is_file():
                    archive.add(path, arcname=str(path.relative_to(SOURCE)))
    lines = ['# Like-load 24-worker fast-empty promotion CPU replay', '',
             'The fixed composite candidate and the isolated fast-empty promotion variant',
             'replayed the same 80 shipped-setting jobs (800 games) per pass in',
             'fixed/variant/variant/fixed order, each with 24 workers on cores 4–27.',
             'All four passes exited 0. Every win turn, digest and search unit',
             'matches the published fixed-candidate rows.', '',
             '| Pass | In-game thread CPU ms | Started UTC | Ended UTC |',
             '|---|---:|---|---|']
    lines += [f'| {label} | {totals[label]:,} | '
              f'{run_conditions[label]["started_utc"]} | '
              f'{run_conditions[label]["completed_utc"]} |' for label in ORDER]
    lines += ['', f'Variant/fixed geometric ABBA ratio: **{ratio:.6f}**.',
              f'Fixed repeat ratio: {result["fixed_repeat_ratio"]:.6f}; '
              f'variant repeat ratio: {result["variant_repeat_ratio"]:.6f}.',
              'Every pass uses the same 24-worker configuration and 12 GiB',
              'RSS safety cap. Both Alchemist tails had exited before this',
              'run; available memory and empty background PID maps at each',
              'pass start are retained in `result.json`. Repeat ratios show',
              'remaining timing drift.',
              f'Forecast-divergence lines per pass: {len(fd_baseline)}.', '',
              'Two-pass A/original CPU totals: fixed '
              f'{arm_totals["fixed"]["trial"]:,}/{arm_totals["fixed"]["old"]:,} ms; '
              'variant '
              f'{arm_totals["variant"]["trial"]:,}/{arm_totals["variant"]["old"]:,} ms.',
              'A extra CPU over original: fixed '
              f'{extra_a_cpu["fixed"]:,} ms; variant {extra_a_cpu["variant"]:,} ms.',
              'These arm totals are descriptive because pass timing can drift.', '',
              '| Deck | Fixed A CPU ms (two passes) | Variant A CPU ms (two passes) | Variant/fixed A |',
              '|---|---:|---:|---:|']
    for deck in sorted(DECKS):
        fixed, variant = deck_cpu[deck]['trial']['fixed'], deck_cpu[deck]['trial']['variant']
        lines.append(f'| {deck} | {fixed:,} | {variant:,} | {variant/fixed:.6f} |')
    lines += ['', 'This is a focused incremental CPU sample, not an all-deck',
              'CPU estimate or a new held-out quality population. This',
              'ABBA checker verifies every game row against the published',
              'fixed candidate and screens incremental cost at 24 workers.',
              '`runs.tar.gz` preserves all pass streams and 640 win/unit files.',
              'SHA-256 hashes are in `receipt.json`.']
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    receipt = {'source_manifest_sha256': MANIFEST_SHA,
               'identity_archive_sha256': sha256(IDENTITY),
               'binary_sha256': {arm: pair[1] for arm, pair in BINARIES.items()},
               'files_sha256': {str(path.relative_to(stage)): sha256(path)
                                for path in sorted(stage.rglob('*')) if path.is_file()}}
    (stage / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    stage.rename(DEST)
    print(json.dumps({'archive': str(DEST), 'variant_fixed_abba_ratio': ratio,
                      'games_verified_per_pass': 800}), flush=True)


if __name__ == '__main__':
    main()
