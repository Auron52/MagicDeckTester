#!/usr/bin/env python3
"""Validate and archive the candidate full-population Jumbo 24 ms replay."""

import gzip
import hashlib
import json
import re
import shutil
import subprocess
import tarfile
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-jumbo-full-b24'
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-complete'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/jumbo-full-b24-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BASE_SHA = '8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
NAME_RE = re.compile(r'(old|trial)__JumboCactuar_fresh_c\d+')
ROW_RE = re.compile(r'^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)$')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def rows(path, nfields):
    found = {}
    for line in path.read_text().splitlines():
        row = line.split()
        assert len(row) == nfields, (path, line)
        seed = int(row[0])
        assert seed not in found
        found[seed] = row[1:]
    return found


def scored(wt):
    return wt if wt > 0 else 9


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_exit'] == 0, 'replay still live or failed'
    assert meta['source_manifest_sha256'] == sha256(BASE / 'manifest.json') == BASE_SHA
    assert meta['binary_sha256'] == sha256(BINARY) == BINARY_SHA
    assert meta['source_tree'] == SOURCE_TREE
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip() == SOURCE_TREE
    assert meta['jobs'] == 200 and meta['games'] == 2000 and meta['seed_base'] == 1524000
    assert meta['budget_ms'] == 24 and meta['workers'] == 1 and meta['rss_cap_gb'] == 4
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    source = json.loads((BASE / 'manifest.json').read_text())
    expected = [dict(job, budget_ms=24) for job in source['jobs'] if NAME_RE.fullmatch(job['name'])]
    assert manifest == {'same_seed_inflight': 0, 'jobs': expected} and len(expected) == 200
    assert sum(job['games'] for job in expected) == 2000

    err = (SOURCE / 'batch.err').read_text()
    banners = re.findall(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=([^\n]+)$', err, re.MULTILINE)
    assert len(banners) == 200 and {name for name, *_ in banners} == {j['name'] for j in expected}
    assert all(depth == '6' and budget == '24' and 'cli(budget)' in source
               for _, depth, budget, source in banners)
    fd = [line for line in err.splitlines() if '[fd-diverge]' in line]
    batch = {}
    for line in (SOURCE / 'batch.out').read_text().splitlines():
        match = ROW_RE.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in batch
            batch[name] = (int(games), int(units), int(cpu))
    assert set(batch) == {j['name'] for j in expected}
    current = {'old': {}, 'trial': {}}
    cpu_ms = {'old': 0, 'trial': 0}
    for job in expected:
        side = NAME_RE.fullmatch(job['name']).group(1)
        name = job['name']
        w = rows(SOURCE / 'wins' / (name + '.wins'), 3)
        u = rows(SOURCE / 'wins' / (name + '.units'), 2)
        assert set(w) == set(u) == set(range(job['seed'], job['seed'] + job['games']))
        assert batch[name][:2] == (job['games'], sum(int(row[0]) for row in u.values()))
        cpu_ms[side] += batch[name][2]
        for seed, row in w.items():
            assert seed not in current[side]
            wt, digest = int(row[0]), row[1]
            assert -1 <= wt <= 8 and re.fullmatch('[0-9a-f]{16}', digest)
            current[side][seed] = {'wt': wt, 'digest': digest, 'units': int(u[seed][0])}
    assert set(current['old']) == set(current['trial']) == set(range(1524000, 1525000))
    baseline = json.load(gzip.open(BASE / 'all-games.json.gz', 'rt'))['JumboCactuar']
    changed = {'old': {'wt': 0, 'digest': 0, 'units': 0}, 'trial': {'wt': 0, 'digest': 0, 'units': 0}}
    earlier = later = equal = 0
    paired = []
    for seed in sorted(current['old']):
        for side in ('old', 'trial'):
            row = current[side][seed]
            prior = baseline[side][str(seed)]
            for field in changed[side]:
                changed[side][field] += row[field] != prior[field]
        old, trial = current['old'][seed], current['trial'][seed]
        delta = scored(trial['wt']) - scored(old['wt'])
        if delta < 0: earlier += 1
        elif delta > 0: later += 1
        else: equal += 1
        if delta:
            paired.append({'seed': seed, 'old_wt': old['wt'], 'trial_wt': trial['wt'], 'delta': delta,
                           'b20_old_wt': baseline['old'][str(seed)]['wt'],
                           'b20_trial_wt': baseline['trial'][str(seed)]['wt']})
    delta_sum = sum(row['delta'] for row in paired)
    units = {side: sum(row['units'] for row in current[side].values()) for side in current}
    result = {'status': 'COMPLETE', 'scope': 'candidate full held-out Jumbo 1524000–1524999 at 24 ms',
              'jobs': 200, 'games': 2000, 'cli_banners': len(banners), 'fd_lines': fd,
              'earlier': earlier, 'later': later, 'same_turn': equal,
              'paired_turn_delta_sum': delta_sum, 'paired_mean_delta': delta_sum / 1000,
              'mean_old': sum(scored(x['wt']) for x in current['old'].values()) / 1000,
              'mean_trial': sum(scored(x['wt']) for x in current['trial'].values()) / 1000,
              'cpu_ms': cpu_ms, 'trial_over_old_cpu_ratio': cpu_ms['trial'] / cpu_ms['old'],
              'units': units, 'trial_over_old_units_ratio': units['trial'] / units['old'],
              'vs_b20_changes': changed, 'paired_turn_changes': paired}
    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json'):
        shutil.copy2(SOURCE / name, stage / name)
    with gzip.open(stage / 'all-games.json.gz', 'wt') as out:
        json.dump({'JumboCactuar': {side: {str(seed): row for seed, row in current[side].items()}
                                    for side in current}}, out, sort_keys=True)
    with gzip.open(stage / 'batch.out.gz', 'wb') as out:
        out.write((SOURCE / 'batch.out').read_bytes())
    with gzip.open(stage / 'batch.err.gz', 'wb') as out:
        out.write((SOURCE / 'batch.err').read_bytes())
    with tarfile.open(stage / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted((SOURCE / 'wins').glob('*')):
            archive.add(path, arcname=path.name)
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Candidate full-population Jumbo at 24 ms', '',
             'Comparison-only replay of the 1,000 independent 1524000–1524999 Jumbo seeds in the',
             'published composite 69-deck population. Only the per-job budget changed from the',
             'deck play setting 20 ms to 24 ms; depth remains 6. Source, binary and flags are pinned.',
             f'All 2,000 games exited 0 with {len(banners)} CLI banners and {len(fd)} forecast divergences.', '',
             f'Original mean {result["mean_old"]:.4f}; A mean {result["mean_trial"]:.4f}; paired delta {result["paired_mean_delta"]:+.4f}.',
             f'{earlier} A earlier, {later} A later, {equal} same-turn.',
             f'A/original within-run CPU {result["trial_over_old_cpu_ratio"]:.4f}; units {result["trial_over_old_units_ratio"]:.4f}.',
             f'Against 20 ms: old changes {changed["old"]}; A changes {changed["trial"]}.',
             'This does not measure causal 24-vs-20 CPU cost. No shipped profile or adoption state changed.', '',
             '## Paired turn changes', '']
    if paired:
        lines += ['| Seed | Original | A | Delta | At 20 ms original/A |', '|---:|---:|---:|---:|---:|']
        lines += [f'| {x["seed"]} | {x["old_wt"]} | {x["trial_wt"]} | {x["delta"]:+d} | '
                  f'{x["b20_old_wt"]}/{x["b20_trial_wt"]} |' for x in paired]
    else:
        lines.append('None.')
    (stage / 'report.md').write_text('\n'.join(lines) + '\n')
    (stage / 'receipt.json').write_text(json.dumps(
        {str(p.relative_to(stage)): sha256(p) for p in sorted(stage.rglob('*')) if p.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
