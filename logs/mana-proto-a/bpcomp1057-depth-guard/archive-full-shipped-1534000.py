#!/usr/bin/env python3
"""Validate and publish the sixth 69-deck candidate population at shipped play settings."""

import gzip
import hashlib
import json
import re
import shutil
import tarfile
from collections import Counter, defaultdict
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-full-shipped-1534000'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1534000-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
PRIOR = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-shipped-1533000-complete'
MANIFEST_SHA = '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
SOURCE_COMMIT = '841e0598e'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    assert sha256(SOURCE / 'manifest.json') == MANIFEST_SHA
    assert sha256(BINARY) == BINARY_SHA
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
    assert meta['seed_base'] == 1534000 and meta['games_per_arm'] == 1000
    assert meta['jobs'] == 13800 and meta['games'] == 138000
    assert meta['workers'] == 28 and meta['rss_cap_gb'] == 16.0
    assert meta['budget_overrides'] == {}
    assert meta['inputs'] == json.loads((PRIOR / 'meta.json').read_text())['inputs']
    assert len(meta['inputs']) == 381
    assert meta['source_commit'] == SOURCE_COMMIT
    assert meta['source_tree'] == SOURCE_TREE and meta['binary_sha256'] == BINARY_SHA
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    result = json.loads((SOURCE / 'result.json').read_text())
    assert result['status'] == 'COMPLETE' and result['source_tree'] == SOURCE_TREE
    assert result['binary_sha256'] == BINARY_SHA and result['seed_base'] == 1534000
    assert result['games_per_arm'] == 1000 and len(result['decks']) == 69
    assert sum(result['deck_mean_counts'].values()) == 69
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    jobs = manifest['jobs']
    assert manifest['same_seed_inflight'] == 0 and len(jobs) == 13800
    job_names = {job['name'] for job in jobs}
    assert len(job_names) == len(jobs)
    assert sum(job['games'] for job in jobs) == 138000
    old = json.loads((PRIOR / 'manifest.json').read_text())
    expected = [dict(job, seed=job['seed'] + 1000, game_index=job['game_index'] + 1000) for job in old['jobs']]
    assert manifest == {'same_seed_inflight': 0, 'jobs': expected}
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == 13800
    assert len(list((SOURCE / 'wins').glob('*.units'))) == 13800
    fd_lines = []
    banners = {}
    streams = sorted(SOURCE.glob('batch*.err'))
    assert streams and (SOURCE / 'batch.err') in streams
    for path in streams:
        with path.open() as stream:
            for line in stream:
                if '[fd-diverge]' in line:
                    fd_lines.append(line)
                match = re.match(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=(.+)$', line)
                if match:
                    name, depth, budget, origin = match.groups()
                    assert name in job_names
                    banners.setdefault(name, []).append((int(depth), int(budget), origin.strip()))
    assert set(banners) == job_names
    assert all(all(entry[:2] == (6, 20) and entry[2] == 'value_play provider=JumboCactuar'
                   for entry in banners[job['name']])
               for job in jobs if '__JumboCactuar_' in job['name'])
    assert len(fd_lines) == len(result['forecast_execution_divergences'])
    repairs = result['forecast_divergence_interleaving_repairs']
    for repair in repairs:
        assert repair['file'] in {path.name for path in streams}
        seen = {}
        with (SOURCE / repair['file']).open() as stream:
            for number, line in enumerate(stream, 1):
                if number in (repair['first_line'], repair['first_line'] + 1):
                    seen[number] = line.rstrip('\n')
                if number > repair['first_line'] + 1:
                    break
        assert seen == {repair['first_line']: repair['raw_first'],
                        repair['first_line'] + 1: repair['raw_second']}
    fd_games = defaultdict(set)
    for row in result['forecast_execution_divergences']:
        arm, job_suffix = row['job'].split('__', 1)
        assert arm in ('old', 'trial') and row['job'] in banners
        fd_games[(job_suffix, int(row['seed']))].add(arm)
    fd_classes = Counter('both' if arms == {'old', 'trial'} else next(iter(arms))
                         for arms in fd_games.values())
    later = [(deck, change['gi'], change['old_wt'], change['new_wt'])
             for deck, row in result['decks'].items()
             for change in row['changes'] if change['kind'] in ('later', 'lost')]

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz',
                 'main69-table.md'):
        shutil.copy2(SOURCE / name, stage / name)
    for path in sorted(SOURCE.glob('batch*.out')):
        shutil.copy2(path, stage / path.name)
    (stage / 'wall').mkdir()
    shutil.copy2(SOURCE / 'wall/all.txt', stage / 'wall/all.txt')
    (stage / 'fd-lines.txt').write_text(''.join(fd_lines))
    (stage / 'fd-repairs.json').write_text(json.dumps(repairs, indent=2) + '\n')
    (stage / 'fd-summary.json').write_text(json.dumps({
        'lines': len(fd_lines), 'games': len(fd_games), 'classes': dict(fd_classes),
        'interleaving_repairs': len(repairs),
        'by_game': [{'job_suffix': suffix, 'seed': seed, 'arms': sorted(arms)}
                    for (suffix, seed), arms in sorted(fd_games.items())]
    }, indent=2) + '\n')
    for path in streams:
        with path.open('rb') as src, gzip.open(stage / (path.name + '.gz'), 'wb') as out:
            shutil.copyfileobj(src, out)
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname=path.name)

    counts = result['deck_mean_counts']
    changes = result['game_change_counts']
    lines = ['# Composite breakpoint guard: sixth fresh shipped-settings population', '',
             'Comparison-only candidate on 69 decks, fresh seeds 1534000–1534999,',
             '1,000 paired seeds per deck. Every deck uses its shipped play',
             'profile, including Jumbo Cactuar at 20 ms.',
             'Both arms use the same budget, binary, source and shared flags.',
             f'Final engine exit 0; analyzer verified 13,800 jobs and 138,000 games.',
             f'Manifest SHA-256 `{MANIFEST_SHA}`; binary SHA-256 `{BINARY_SHA}`;',
             f'candidate source tree `{SOURCE_TREE}`.', '',
             f'Deck means better/tie/worse: {counts.get("better", 0)}/{counts.get("tie", 0)}/{counts.get("worse", 0)}.',
             f'Games earlier/later/recovered/lost: {changes.get("earlier", 0)}/{changes.get("later", 0)}/'
             f'{changes.get("recovered", 0)}/{changes.get("lost", 0)}.',
             f'A/original within-run CPU {result["per_game_thread_cpu_ratio"]:.5f}.',
             f'{len(fd_lines)} forecast-divergence lines across {len(fd_games)} games: '
             f'{fd_classes.get("old", 0)} original-only, {fd_classes.get("trial", 0)} A-only, '
             f'{fd_classes.get("both", 0)} in both arms.',
             f'{len(repairs)} split stderr divergence record(s) reconstructed with raw lines retained.',
             'The concurrent depth-8 tails and matched CPU replay may contend;',
             'this internal A/original ratio does not measure the causal',
             'cost of the composite change.', '',
             '## Candidate later or lost games', '']
    if later:
        lines += ['| Deck | Seed | Original turn | A turn |', '|---|---:|---:|---:|']
        lines += [f'| {deck} | {seed} | {old} | {new} |' for deck, seed, old, new in later]
        lines += ['', 'Each row requires an exact candidate depth-8/unlimited recovery replay.']
    else:
        lines.append('None.')
    lines += ['', 'No shared defaults, profile, ground truth or adoption state changed.',
              'See `main69-table.md` for every deck. The archive includes all per-job',
              'win and unit rows, engine streams, wall report and SHA-256 receipt.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
