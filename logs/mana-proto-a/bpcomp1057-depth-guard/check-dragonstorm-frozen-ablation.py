#!/usr/bin/env python3
"""Verify and publish the two-seed frozen and explicit-flag Dragonstorm comparison."""

import gzip
import hashlib
import json
import re
import shutil
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
FROZEN = S8 / 'bpcomp1057dg-dragonstorm-frozen'
ABLATION = S8 / 'bpcomp1057dg-dragonstorm-ablation-explicit'
UNSET = S8 / 'bpcomp1057dg-dragonstorm-ablation'
FULL = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-b24-1525000-complete'
DEST = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-frozen-ablation-complete'
SEEDS = (1525305, 1525413)
ARMS = ('old', 'trial')
VARIANTS = ('none', 'seq', 'guard', 'both')
FLAGS = {
    'none': {'MTG_BP_DEV_SEQ_ALL': '0', 'MTG_DVS_DEFER_DEPTH_GUARD': '0'},
    'seq': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '0'},
    'guard': {'MTG_BP_DEV_SEQ_ALL': '0', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
    'both': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
}


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def outcomes(directory, jobs):
    assert len(list((directory / 'wins').glob('*.wins'))) == len(jobs)
    assert len(list((directory / 'wins').glob('*.units'))) == len(jobs)
    lines = (directory / 'batch.err').read_text().splitlines()
    banners = [line for line in lines if line.startswith('[play] ')]
    assert len(banners) == len(jobs)
    assert all(re.fullmatch(r'\[play\] \S+ depth=5 budget=20ms source=value_play provider=Dragonstorm',
                            line) for line in banners)
    assert not any('[fd-diverge]' in line for line in lines)
    out = {}
    for job in jobs:
        name, seed = job['name'], job['seed']
        w = (directory / 'wins' / (name + '.wins')).read_text().split()
        u = (directory / 'wins' / (name + '.units')).read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == seed
        out[name] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    return out


def main():
    assert not DEST.exists(), DEST
    source_manifest = json.loads((FROZEN / 'manifest.json').read_text())
    jobs = source_manifest['jobs']
    assert source_manifest['same_seed_inflight'] == 0 and len(jobs) == 4
    assert {job['seed'] for job in jobs} == set(SEEDS)
    assert {job['name'].split('__', 1)[0] for job in jobs} == set(ARMS)
    fm = json.loads((FROZEN / 'meta.json').read_text())
    am = json.loads((ABLATION / 'meta.json').read_text())
    assert fm['status'] == am['status'] == 'ENGINE_COMPLETE'
    assert fm['arms']['candidate']['engine_exit'] == fm['arms']['frozen']['engine_exit'] == 0
    assert fm['arms']['candidate']['shared_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                                       'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert fm['arms']['frozen']['shared_flags'] == {}
    assert fm['arms']['candidate']['source_tree'] == am['source_tree'] == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
    assert fm['arms']['frozen']['source_tree'] == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
    assert sha256(ABLATION / 'none/manifest.json') == sha256(FROZEN / 'manifest.json')
    assert set(am['variants']) == set(VARIANTS)
    assert all(am['variants'][name]['engine_exit'] == 0 and am['variants'][name]['flags'] == FLAGS[name]
               for name in VARIANTS)
    with gzip.open(FULL / 'all-games.json.gz', 'rt') as stream:
        full = json.load(stream)['Dragonstorm']
    measured = {'frozen': outcomes(FROZEN / 'frozen', jobs),
                'candidate': outcomes(FROZEN / 'candidate', jobs)}
    for name in VARIANTS:
        assert sha256(ABLATION / name / 'manifest.json') == sha256(FROZEN / 'manifest.json')
        measured[name] = outcomes(ABLATION / name, jobs)
    for job in jobs:
        name, seed = job['name'], job['seed']
        arm = name.split('__', 1)[0]
        row = full[arm][str(seed)]
        assert measured['candidate'][name] == {key: row[key] for key in ('wt', 'digest', 'units')}
        assert measured['both'][name] == measured['seq'][name] == measured['candidate'][name]
        assert measured['none'][name] == measured['guard'][name] == measured['frozen'][name]
    # The first exploratory ablation left flags unset. Since SEQ_ALL defaults on
    # in this candidate source, all four of its labels are actually seq-on.
    um = json.loads((UNSET / 'meta.json').read_text())
    assert um['status'] == 'ENGINE_COMPLETE'
    assert all(outcomes(UNSET / name, jobs) == measured['candidate'] for name in VARIANTS)

    stage = DEST.with_name(DEST.name + '-staging')
    assert not stage.exists(), stage
    stage.mkdir()
    for source, label in ((FROZEN, 'frozen-control'), (ABLATION, 'explicit-ablation'),
                          (UNSET, 'unset-exploratory')):
        shutil.copytree(source, stage / label)
    result = {'status': 'COMPLETE', 'seeds': SEEDS, 'source_population': 'full-b24-1525000',
              'candidate_population_receipt_sha256': sha256(FULL / 'receipt.json'),
              'outcomes': measured, 'forecast_divergences': 0,
              'conclusion': 'SEQ_ALL improves original 1525305 T5 to T4; A remains T5. '
                            'Guard has no effect on either seed. A-later 1525413 predates composite.'}
    (stage / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    lines = ['# Dragonstorm losses: frozen control and explicit flag ablation', '',
             'All focused candidate reruns match the complete 1525000 population',
             'exactly in win turn, digest and units. All jobs exited 0 at the',
             'Dragonstorm play profile (depth 5, 20 ms) with no forecast divergence.', '',
             '| Seed | Arm | Frozen i137 | Candidate SEQ=0 | Candidate SEQ=1 |',
             '|---:|---|---:|---:|---:|']
    for seed in SEEDS:
        for arm in ARMS:
            name = next(job['name'] for job in jobs if job['seed'] == seed and job['name'].startswith(arm + '__'))
            lines.append(f'| {seed} | {arm} | {measured["frozen"][name]["wt"]} | '
                         f'{measured["none"][name]["wt"]} | {measured["seq"][name]["wt"]} |')
    lines += ['', '`MTG_BP_DEV_SEQ_ALL=1` makes the original arm find a turn-4',
              'win at 1525305; A remains turn 5. The second A-later game,',
              '1525413, is present on frozen i137. Explicit guard 0/1 has no',
              'effect on either seed. With both flags explicitly off, all four',
              'candidate rows match frozen i137 in win turn, digest and units.',
              'The composite fix improves the original arm on one seed but does',
              'not close A’s finite-budget gap there. These two games leave',
              'Dragonstorm net +0.002 on the full population, failing adoption.', '',
              'An exploratory run with the flags unset is retained as evidence',
              'of a setup error: this candidate source defaults SEQ_ALL to on,',
              'so its four labels all measured the seq-on behavior. The explicit',
              'ablation above is the valid comparison.', '']
    (stage / 'report.md').write_text('\n'.join(lines))
    (stage / 'receipt.json').write_text(json.dumps({str(path.relative_to(stage)): sha256(path)
                                                   for path in sorted(stage.rglob('*')) if path.is_file()},
                                                  indent=2) + '\n')
    stage.rename(DEST)
    print(DEST / 'report.md')


if __name__ == '__main__':
    main()
