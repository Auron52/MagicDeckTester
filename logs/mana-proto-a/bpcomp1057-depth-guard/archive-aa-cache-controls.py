#!/usr/bin/env python3
"""Validate and archive five AA d8 controls under a smaller cache budget."""

import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
SOURCE = S8 / 'bpcomp1057dg-aa-cache8-controls'
PRIOR = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-d8'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/aa-cache8-controls-complete'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
MANIFEST_SHA = '94783c0b28005f5f98df8be48cb5af81092f75a546f81be1db5c1a7e1dd93ebd'
SEEDS = (1523453, 1523669, 1523850, 1523885, 1523948)


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def main():
    assert not DEST.exists(), DEST
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'COMPLETE' and meta['engine_own_exit'] == 0
    assert meta['source_tree'] == SOURCE_TREE and meta['binary_sha256'] == BINARY_SHA
    assert meta['manifest_sha256'] == sha256(SOURCE / 'manifest.json') == MANIFEST_SHA
    assert meta['seeds'] == list(SEEDS) and meta['workers'] == 1
    assert meta['rss_cap_gb'] == 8 and meta['mem_budget_mb'] == 8192
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                           'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    manifest = json.loads((SOURCE / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 5
    expected = []
    results = {}
    for seed in SEEDS:
        prior_dir = PRIOR / str(seed)
        prior_meta = json.loads((prior_dir / 'meta.json').read_text())
        assert prior_meta['status'] == 'COMPLETE' and prior_meta['recovered'] is True
        assert prior_meta['binary_sha256'] == BINARY_SHA and prior_meta['source_tree'] == SOURCE_TREE
        prior_manifest = json.loads((prior_dir / 'manifest.json').read_text())
        assert len(prior_manifest['jobs']) == 1
        expected.append(prior_manifest['jobs'][0])
        assert meta['prior'][str(seed)] == {'result': prior_meta['result'],
                                           'manifest_sha256': sha256(prior_dir / 'manifest.json')}
        name = f'trial__AccomplishedAlchemist_{seed}_d8b0'
        wins = (SOURCE / 'wins' / (name + '.wins')).read_text().split()
        units = (SOURCE / 'wins' / (name + '.units')).read_text().split()
        assert len(wins) == 3 and len(units) == 2
        assert int(wins[0]) == int(units[0]) == seed
        result = {'wt': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
        assert re.fullmatch(r'[0-9a-f]{16}', wins[2])
        assert result == prior_meta['result']
        results[str(seed)] = result
    assert manifest['jobs'] == expected
    assert len(list((SOURCE / 'wins').glob('*.wins'))) == 5
    assert len(list((SOURCE / 'wins').glob('*.units'))) == 5
    err = (SOURCE / 'batch.err').read_text()
    banners = re.findall(r'^\[play\] (\S+) depth=8 budget=0ms source=cli', err, re.MULTILINE)
    assert set(banners) == {job['name'] for job in expected} and len(banners) == 5
    assert 'budget=8192MB' in err and 'rss_cap=8.00G' in err
    fd_lines = [line for line in err.splitlines() if '[fd-diverge]' in line]
    assert not fd_lines
    batch_rows = re.findall(r'^(\S+): played=1 avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=\d+$',
                            (SOURCE / 'batch.out').read_text(), re.MULTILINE)
    assert len(batch_rows) == 5 and {name for name, _ in batch_rows} == set(banners)
    for name, units in batch_rows:
        seed = int(name.split('_')[-2])
        assert int(units) == results[str(seed)]['units']

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for name in ('manifest.json', 'meta.json', 'batch.out', 'batch.err'):
        shutil.copy2(SOURCE / name, stage / name)
    for name in ('wins', 'traces'):
        if (SOURCE / name).exists():
            shutil.copytree(SOURCE / name, stage / name)
    (stage / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
    lines = ['# Alchemist depth-8 cache-budget controls', '',
             'Five exact candidate A-only depth-8/unlimited replays use the same',
             'pinned binary, source, job templates and composite flags as their',
             'previous archived recoveries. Only the existing cache-memory budget',
             'is explicitly set to 8,192 MiB; the process RSS cap is 8 GiB.',
             'All five jobs exited 0 with one CLI depth-8/budget-0 banner each,',
             'no forecast divergence, and **identical win turn, digest and units**',
             'to the prior default-cache runs. This focused check supports a',
             'lower-cache retry if seed 1523401 exhausts its current 24 GiB cap;',
             'it does not establish recovery for that seed.', '',
             '| Seed | Win turn | Digest | Units |', '|---:|---:|---|---:|']
    lines += [f'| {seed} | {results[str(seed)]["wt"]} | `{results[str(seed)]["digest"]}` | '
              f'{results[str(seed)]["units"]:,} |' for seed in SEEDS]
    lines += ['', f'Binary SHA-256 `{BINARY_SHA}`; source tree `{SOURCE_TREE}`;',
              f'manifest SHA-256 `{MANIFEST_SHA}`. No shared defaults changed.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps(
        {str(path.relative_to(stage)): sha256(path)
         for path in sorted(stage.rglob('*')) if path.is_file()}, indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
