#!/usr/bin/env python3
"""Validate and archive the fresh Dragonstorm/Goblins paired remeasure."""

import copy
import gzip
import hashlib
import json
import re
import shutil
import subprocess
import tarfile
from collections import Counter, defaultdict
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1526000-complete/manifest.json'
SOURCE = S8 / 'bpcomp1057dg-failing-decks-fresh-1527000'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/failing-decks-fresh-1527000-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BASE_SHA = 'b742d457d3f4a15612c88f9b52f59a70575cc122da395830bbed8552f10e88d1'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
DECKS = ('Dragonstorm', 'Goblins')
SEED_BASE = 1527000
CHUNKS = 500
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)$')
BANNER_RE = re.compile(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=(.+)$')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def scored(turn):
    return turn if turn > 0 else 9


def rows(path, fields):
    found = {}
    for line in path.read_text().splitlines():
        row = line.split()
        assert len(row) == fields, (path, line)
        seed = int(row[0])
        assert seed not in found
        found[seed] = row[1:]
    return found


def expected_jobs():
    source = json.loads(BASE.read_text())
    assert source['same_seed_inflight'] == 0
    templates = {}
    for deck in DECKS:
        for arm in ('old', 'trial'):
            matching = [job for job in source['jobs'] if job['name'] == f'{arm}__{deck}_fresh_c0']
            assert len(matching) == 1
            templates[(deck, arm)] = matching[0]
    jobs = []
    for deck in DECKS:
        for chunk in range(CHUNKS):
            for arm in (('old', 'trial') if chunk % 2 == 0 else ('trial', 'old')):
                job = copy.deepcopy(templates[(deck, arm)])
                job.update(name=f'{arm}__{deck}_fresh_c{chunk}',
                           seed=SEED_BASE + chunk * 10, game_index=SEED_BASE + chunk * 10)
                jobs.append(job)
    return jobs


def main():
    assert not DEST.exists(), DEST
    assert sha256(BASE) == BASE_SHA and sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
    assert meta['source_manifest_sha256'] == BASE_SHA
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['decks'] == list(DECKS) and meta['seed_base'] == SEED_BASE
    assert meta['games_per_arm_per_deck'] == 5000 and meta['jobs'] == 2000
    assert meta['games'] == 20000 and meta['workers'] == 2 and meta['rss_cap_gb'] == 8
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    jobs = expected_jobs()
    assert json.loads((SOURCE / 'manifest.json').read_text()) == {'same_seed_inflight': 0, 'jobs': jobs}
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == len(jobs)
    assert len(list((SOURCE / 'wins').glob('*.units'))) == len(jobs)
    names = {job['name'] for job in jobs}

    batch = {}
    for line in (SOURCE / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, played, units, cpu = match.groups()
            assert name in names and name not in batch
            batch[name] = (int(played), int(units), int(cpu))
    assert set(batch) == names
    banners = {}
    fd_lines = []
    for line in (SOURCE / 'batch.err').read_text().splitlines():
        match = BANNER_RE.fullmatch(line)
        if match:
            name, depth, budget, origin = match.groups()
            assert name in names and name not in banners
            banners[name] = (int(depth), int(budget), origin)
        if '[fd-diverge]' in line:
            fd_lines.append(line)
    assert set(banners) == names
    for deck, depth, budget in (('Dragonstorm', 5, 20), ('Goblins', 7, 60)):
        assert all(banners[name][:2] == (depth, budget) and 'value_play' in banners[name][2]
                   for name in names if f'__{deck}_' in name)

    all_games = {deck: {'old': {}, 'trial': {}} for deck in DECKS}
    cpu_ms = {deck: {'old': 0, 'trial': 0} for deck in DECKS}
    for job in jobs:
        name = job['name']
        arm, rest = name.split('__', 1)
        deck = rest.split('_fresh_c', 1)[0]
        wins = rows(SOURCE / 'wins' / (name + '.wins'), 3)
        units = rows(SOURCE / 'wins' / (name + '.units'), 2)
        assert set(wins) == set(units) == set(range(job['seed'], job['seed'] + 10))
        assert batch[name][:2] == (10, sum(int(row[0]) for row in units.values()))
        cpu_ms[deck][arm] += batch[name][2]
        for seed, win in wins.items():
            turn, digest = int(win[0]), win[1]
            assert -1 <= turn <= 8 and re.fullmatch(r'[0-9a-f]{16}', digest)
            assert seed not in all_games[deck][arm]
            all_games[deck][arm][str(seed)] = {'wt': turn, 'digest': digest,
                                               'units': int(units[seed][0])}
    seed_set = {str(seed) for seed in range(SEED_BASE, SEED_BASE + 5000)}
    result = {'status': 'COMPLETE', 'scope': 'candidate fresh 5000 paired seeds per failing deck',
              'source_tree': SOURCE_TREE, 'binary_sha256': BINARY_SHA,
              'source_manifest_sha256': BASE_SHA,
              'manifest_sha256': sha256(SOURCE / 'manifest.json'),
              'seed_base': SEED_BASE, 'games_per_arm_per_deck': 5000,
              'jobs': 2000, 'games': 20000, 'cli_banners': len(banners),
              'decks': {}, 'fd_lines': len(fd_lines)}
    for deck in DECKS:
        current = all_games[deck]
        assert set(current['old']) == set(current['trial']) == seed_set
        changes = []
        deltas = []
        for seed in sorted(seed_set, key=int):
            old, trial = current['old'][seed]['wt'], current['trial'][seed]['wt']
            delta = scored(trial) - scored(old)
            deltas.append(delta)
            if delta:
                changes.append({'seed': int(seed), 'old_wt': old,
                                'trial_wt': trial, 'delta': delta})
        result['decks'][deck] = {'mean_old': sum(scored(x['wt']) for x in current['old'].values()) / 5000,
                                  'mean_trial': sum(scored(x['wt']) for x in current['trial'].values()) / 5000,
                                  'paired_turn_delta_sum': sum(deltas),
                                  'earlier': sum(x < 0 for x in deltas),
                                  'later': sum(x > 0 for x in deltas),
                                  'cpu_ms': cpu_ms[deck],
                                  'A_over_old_cpu_ratio': cpu_ms[deck]['trial'] / cpu_ms[deck]['old'],
                                  'paired_turn_changes': changes}
    fd_games = defaultdict(set)
    fd_unparsed = []
    for line in fd_lines:
        seed_match = re.search(r'\bseed=(\d+)\b', line)
        job_match = re.search(r'\bjob=(\S+)\b', line)
        if seed_match and job_match and job_match.group(1) in names:
            arm, suffix = job_match.group(1).split('__', 1)
            fd_games[(suffix, int(seed_match.group(1)))].add(arm)
        else:
            fd_unparsed.append(line)
    classes = Counter('both' if arms == {'old', 'trial'} else next(iter(arms))
                      for arms in fd_games.values())
    result['fd_games'] = len(fd_games)
    result['fd_classes'] = dict(classes)
    result['fd_unparsed_lines'] = len(fd_unparsed)

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json'):
        shutil.copy2(SOURCE / name, stage / name)
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    (stage / 'fd-lines.txt').write_text('\n'.join(fd_lines) + ('\n' if fd_lines else ''))
    with gzip.open(stage / 'all-games.json.gz', 'wt') as out:
        json.dump(all_games, out, sort_keys=True)
    for name in ('batch.out', 'batch.err'):
        with (SOURCE / name).open('rb') as src, gzip.open(stage / (name + '.gz'), 'wb') as out:
            shutil.copyfileobj(src, out)
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname=path.name)
    lines = ['# Candidate fresh remeasure of Dragonstorm and Goblins', '',
             '5,000 fresh paired seeds per deck (1527000–1531999), using the pinned',
             'composite candidate at each deck\'s shipped play depth and budget.',
             'Both arms share the binary and flags. The exact job templates come from',
             'the completed 1526000 population; only seed, game index and chunk name change.',
             f'All 2,000 jobs and 20,000 games exited 0; {len(banners)} play banners verified.',
             f'Binary SHA-256 `{BINARY_SHA}`; source tree `{SOURCE_TREE}`;',
             f'manifest SHA-256 `{result["manifest_sha256"]}`.', '',
             '| Deck | Original mean | A mean | A−original turn sum | A earlier / later | A/original CPU |',
             '|---|---:|---:|---:|---:|---:|']
    for deck in DECKS:
        row = result['decks'][deck]
        lines.append(f'| {deck} | {row["mean_old"]:.4f} | {row["mean_trial"]:.4f} | '
                     f'{row["paired_turn_delta_sum"]:+d} | {row["earlier"]}/{row["later"]} | '
                     f'{row["A_over_old_cpu_ratio"]:.5f} |')
    lines += ['', f'{len(fd_lines)} raw forecast-divergence lines in {len(fd_games)} parsed games;',
              f'classes {dict(classes)}; {len(fd_unparsed)} unparsed lines. Exact lines retained.',
              'Any A-later game requires an exact candidate depth-8/unlimited recovery replay.',
              'No shared defaults, profiles, ground truth or adoption state changed.', '',
              '## Paired turn changes', '']
    for deck in DECKS:
        lines += [f'### {deck}', '']
        changes = result['decks'][deck]['paired_turn_changes']
        if changes:
            lines += ['| Seed | Original | A | Delta |', '|---:|---:|---:|---:|']
            lines += [f'| {row["seed"]} | {row["old_wt"]} | {row["trial_wt"]} | {row["delta"]:+d} |'
                      for row in changes]
        else:
            lines.append('None.')
        lines.append('')
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps(
        {str(path.relative_to(stage)): sha256(path) for path in sorted(stage.rglob('*')) if path.is_file()},
        indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
