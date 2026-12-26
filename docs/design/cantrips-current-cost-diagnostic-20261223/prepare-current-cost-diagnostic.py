#!/usr/bin/env python3
"""Prepare, never run, two physical games after a qualified over-3x cost result."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shutil


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    with Path(path).open('x') as output:
        output.write(json.dumps(value, indent=2, sort_keys=True) + '\n')


def select(comparison):
    worst = comparison['decks']['cantrips']['worst_case']
    names = comparison['pooled_shapes'][worst]['jobs']
    rows = sorted((row for row in comparison['physical_outcomes']
                   if row['job'] in names),
                  key=lambda row: (row['units'], row['job'], row['game_index']))
    require(len(rows) >= 2, 'Need at least two physical games in the worst shape')
    expensive = rows[-1]
    representative = rows[(len(rows) - 1) // 2]
    require(expensive != representative, 'Diagnostic games must differ')
    return worst, [('expensive', expensive), ('representative', representative)]


def make_manifest(manifest, selected):
    originals = {job['name']: job for job in manifest['jobs']}
    jobs = []
    for label, physical in selected:
        job = copy.deepcopy(originals[physical['job']])
        require(job['flags'] and all(job['flags'].values()), 'Only current1111')
        require('Cantrips/' in job['deck'], 'Only Cantrips diagnostic games')
        require(physical['physical_seed'] == job['seed'] + physical['game_index'],
                'Original physical identity is inconsistent')
        job.update(name='diagnostic_' + label, seed=physical['physical_seed'],
                   game_index=physical['game_index'], games=1, weight=0)
        jobs.append(job)
    return {'jobs': jobs}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cost_stage', type=Path)
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    cost = args.cost_stage.resolve()
    dest = args.destination.resolve()
    require(not dest.exists(), 'Never overwrite a diagnostic stage')
    require(cost not in dest.parents and dest not in cost.parents,
            'Diagnostic stage must be separate from the timed stage')
    comparison = read(cost / 'comparison.json')
    st = read(cost / 'STAGED.json')
    require(comparison['status'] == 'PRELIMINARY_ACTUAL_SEARCHED_PLAY_COST',
            'Require actual strict cost comparison')
    require(comparison['within_three_times'] is False
            and comparison['candidate_over_hinata'] > 3,
            'Profile only after a completed over-3x result')
    require(comparison['metric'] == 'searched_depth_budget_pooled_seeds_v2',
            'Unexpected cost metric')
    require(len(comparison['physical_outcomes']) == 1700,
            'Never select from a partial timed sample')
    require(comparison['stage_sha256'] == sha(cost / 'STAGED.json'),
            'Comparison stage mismatch')
    for key in ('source_tree', 'test_tree'):
        require(comparison[key] == st[key], key + ' mismatch')
    require(comparison['same_binary_sha256'] == st['binary_sha256'],
            'Comparison binary mismatch')
    for name in ('launcher-exit.json', 'ROOT_2H_EXIT.json'):
        receipt = read(cost / name)
        require(receipt['exit_code'] == 0
                and receipt['stage_sha256'] == sha(cost / 'STAGED.json'),
                'Require actual normal parent and timer exits')
    spec = importlib.util.spec_from_file_location('qualified_cost', cost / 'driver.py')
    driver = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(driver)
    driver.verify_stage(cost)
    driver.verify_pins(comparison['final_pins'], cost)
    worst, selected = select(comparison)
    manifest = make_manifest(read(cost / 'manifest.json'), selected)
    dest.mkdir(parents=True)
    for directory in ('bin', 'src', 'lib'):
        shutil.copytree(cost / directory, dest / directory)
    # The timed stage bundles jemalloc and pins the other host dependencies.
    # The explicit-loader diagnostic needs the entire same-byte closure locally.
    library_origins = {}
    for line in st['library_resolution']['ldd'].splitlines():
        if 'linux-vdso' in line:
            continue
        match = re.match(r'\s*(\S+) => (/\S+) \(', line)
        if match:
            name, origin = match.groups()
        else:
            match = re.match(r'\s*(/\S+) \(', line)
            require(match is not None, 'Unparsed qualified dependency: ' + line)
            origin = match[1]
            name = Path(origin).name
        resolved = Path(origin).resolve()
        expected = st['library_resolution']['pins'].get(str(resolved))
        require(expected is not None and sha(resolved) == expected,
                'Qualified host dependency changed: ' + origin)
        target = dest / 'lib' / name
        if target.exists():
            require(sha(target) == expected, 'Bundled dependency mismatch: ' + name)
        else:
            shutil.copy2(resolved, target)
        library_origins[str(target.relative_to(dest))] = {
            'origin': str(resolved), 'sha256': expected}
    require({item['origin'] for item in library_origins.values()}
            == set(st['library_resolution']['pins']), 'Incomplete runtime closure')
    shutil.copytree(cost / 'decks/Cantrips', dest / 'decks/Cantrips')
    write(dest / 'manifest.json', manifest)
    shutil.copy2(__file__, dest / 'prepare-current-cost-diagnostic.py')
    pins = driver.tree_files(dest)
    # Verify each copied byte against its immutable timed-run counterpart.
    for relative, expected in pins.items():
        if relative in library_origins:
            require(expected == library_origins[relative]['sha256'],
                    'Runtime closure copy mismatch: ' + relative)
        elif relative not in ('manifest.json', 'prepare-current-cost-diagnostic.py'):
            require(sha(cost / relative) == expected, 'Copy mismatch: ' + relative)
    driver.verify_stage(cost)
    driver.verify_pins(comparison['final_pins'], cost)
    write(dest / 'STAGED.json', {
        'status': 'TWO_GAME_CURRENT1111_DIAGNOSTIC_PREPARED_NOT_RUN',
        'source_tree': st['source_tree'], 'test_tree': st['test_tree'],
        'binary_sha256': st['binary_sha256'], 'cost_stage': str(cost),
        'cost_comparison_sha256': sha(cost / 'comparison.json'),
        'cost_stage_sha256': sha(cost / 'STAGED.json'),
        'selected_pooled_shape': worst,
        'selection_metric': 'maximum and lower-median deterministic work units; not per-game CPU time',
        'selected_physical_games': dict(selected), 'pins': pins,
        'library_origins': library_origins,
        'scope': 'Preparation only. No engine/sampler launched, no admission or completion certificate. '
                 'Fresh small-lane admission, actual PID capture, supervised completion and separate2h timer required. '
                 'Sampling must finish independently while both games continue to normal completion.'})
    print(json.dumps({'destination': str(dest), 'selected_shape': worst,
                      'selected_games': dict(selected)}, indent=2))


if __name__ == '__main__':
    main()
