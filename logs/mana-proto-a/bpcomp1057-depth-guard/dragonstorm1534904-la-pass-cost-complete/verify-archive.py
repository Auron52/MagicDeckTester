#!/usr/bin/env python3
"""Recheck exact Dragonstorm rows and the fallback start-gate arithmetic."""

import gzip
import json
import math
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASELINE = HERE.parent / 'full-shipped-1534000-complete/all-games.json.gz'
SEED = 1534904
START = re.compile(r'^\[la-pass\] T2 d(\d+) before=(\d+) remaining=(\d+) prev=(\d+) prev2=(\d+) ratio=([\d.]+) estimate=([\d.]+) gate=([\d.]+) (ENTER|SKIP)$')
COMMIT = re.compile(r'^\[la-pass\] T2 d(\d+) COMMIT used=(\d+) delta=(\d+) win=(\d+) value=(\d+)$')


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['source_commit'] == 'f53f6daa99f2168a7123ee795a4ec7ad5976ad19'
    assert meta['source_tree'] == '8d6ecd66fdab600c431e273a29e7f5f04ec3d3e2'
    with gzip.open(BASELINE, 'rt') as stream:
        published = json.load(stream)['Dragonstorm']
    outputs = {}
    for label in ('old_on', 'trial_on', 'trial_off', 'trial_b24_on'):
        control = meta['controls'][label]
        assert control['engine_exit'] == 0
        path = HERE / label
        manifest = json.loads((path / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        arm = label.split('_', 1)[0]
        assert job['name'].startswith(arm + '__Dragonstorm_')
        assert job['seed'] == job['game_index'] == SEED and job['games'] == 1
        files = raw(path / 'wins.tar.gz')
        assert len(files) == 2
        seed, turn, digest = files['wins/' + job['name'] + '.wins'].split()
        useed, units = files['wins/' + job['name'] + '.units'].split()
        assert seed == useed == str(SEED)
        if label == 'trial_b24_on':
            assert job['budget_ms'] == 24
            expected = published['old'][str(SEED)]
            assert (int(turn), digest, int(units)) == (7, expected['digest'], 50706)
        else:
            expected = published[arm][str(SEED)]
            assert (int(turn), digest, int(units)) == (expected['wt'], expected['digest'], expected['units'])
        assert f'{job["name"]}: played=1 ' in (path / 'batch.out').read_text()
        stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
        assert '[fd-diverge]' not in stderr
        outputs[label] = [line for line in stderr.splitlines() if line.startswith('[la-pass]')]
        assert control['flags'].get('MTG_LA_PASS_TRACE') == ('1534904' if label.endswith('_on') else None)
    assert not outputs['trial_off']
    assert len(outputs['old_on']) == 10 and len(outputs['trial_on']) == 9
    assert len(outputs['trial_b24_on']) == 10

    expected_costs = {
        'old_on': [40, 360, 1621, 4336, 18237],
        'trial_on': [40, 360, 1642, 4801],
        'trial_b24_on': [40, 360, 1642, 4801, 21622],
    }
    for label, costs in expected_costs.items():
        lines = outputs[label]
        limit = 21600 if label == 'trial_b24_on' else 18000
        assert lines[0] == f'[la-pass] T2 d0 before=0 remaining={limit} ENTER'
        used = 0
        for depth, cost in enumerate(costs):
            assert lines[2 * depth].startswith(f'[la-pass] T2 d{depth} ')
            match = COMMIT.fullmatch(lines[2 * depth + 1])
            assert match and int(match.group(1)) == depth
            assert int(match.group(3)) == cost
            used += cost
            assert int(match.group(2)) == used
            if depth > 0:
                gate = START.fullmatch(lines[2 * depth])
                assert gate and int(gate.group(1)) == depth
                assert int(gate.group(2)) == used - cost
                assert int(gate.group(3)) == limit - (used - cost)
                assert int(gate.group(4)) == costs[depth - 1]
                assert int(gate.group(5)) == (costs[depth - 2] if depth >= 2 else 0)
                ratio = (costs[depth - 1] / costs[depth - 2]) if depth >= 2 else 6.0
                assert math.isclose(float(gate.group(6)), ratio, abs_tol=1e-5)
                assert math.isclose(float(gate.group(7)), costs[depth - 1] * ratio, abs_tol=0.02)
                assert math.isclose(float(gate.group(8)), 1.1 * (limit - used + cost), abs_tol=0.02)
                assert gate.group(9) == 'ENTER'
        assert used == {'old_on': 24594, 'trial_on': 6843, 'trial_b24_on': 28465}[label]
    skip = START.fullmatch(outputs['trial_on'][-1])
    assert skip and skip.group(9) == 'SKIP' and int(skip.group(1)) == 4
    assert int(skip.group(2)) == 6843 and int(skip.group(3)) == 11157
    assert math.isclose(float(skip.group(7)), 4801 * (4801 / 1642), abs_tol=0.02)
    assert math.isclose(float(skip.group(8)), 1.1 * 11157, abs_tol=0.02)
    assert float(skip.group(7)) > float(skip.group(8))
    b24 = START.fullmatch(outputs['trial_b24_on'][-2])
    assert b24 and b24.group(9) == 'ENTER' and int(b24.group(1)) == 4
    assert int(b24.group(2)) == 6843 and int(b24.group(3)) == 14757
    assert math.isclose(float(b24.group(7)), float(skip.group(7)), abs_tol=0.02)
    assert math.isclose(float(b24.group(8)), 1.1 * 14757, abs_tol=0.02)
    assert 'd4 COMMIT used=28465 delta=21622 win=7 value=0' in outputs['trial_b24_on'][-1]
    print('PASS: exact game rows and measured b20/b24 pass-cost gate arithmetic match archive')


if __name__ == '__main__':
    main()
