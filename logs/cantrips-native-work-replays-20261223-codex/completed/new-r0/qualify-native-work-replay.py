#!/usr/bin/env python3
"""Qualify complete exact-target replay, preserving all original outcome differences."""
import argparse
import datetime
import hashlib
import importlib.util
import json
from pathlib import Path
import re


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text())


def require(value, message):
    if not value:
        raise ValueError(message)


def fold(digest):
    value = 1469598103934665603
    for octet in int(digest, 16).to_bytes(8, 'little'):
        value = ((value ^ octet) * 1099511628211) & ((1 << 64) - 1)
    return f'{value:016x}'


def saved_row(path, fields, game_index):
    rows = [line.split() for line in path.read_text().splitlines()
            if line.strip() and not line.startswith('#')]
    require(len(rows) == 1 and len(rows[0]) == fields
            and rows[0][0] == str(game_index), 'Wrong saved physical identity')
    return rows[0][1:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('--admission-input', type=Path, required=True)
    args = parser.parse_args()
    stage = args.stage.resolve()
    st = read(stage / 'STAGED.json')
    stage_sha = sha(stage / 'STAGED.json')
    parent, launch, timer, engine, end, complete, started = (
        read(stage / name) for name in ('ROOT_PARENT.json', 'launcher-exit.json',
        'ROOT_2H_EXIT.json', 'ENGINE_STARTED.json', 'ENGINE_EXIT.json',
        'ROOT_PARENT_COMPLETE.json', 'STARTED.json'))
    for item in (parent, launch, timer, engine, end, complete, started):
        require(item['stage_sha256'] == stage_sha, 'Receipt stage mismatch')
    for item in (launch, timer, end, complete):
        require(item['exit_code'] == 0, 'Require actual normal completion0')
    require(end['normal_exit'] is True, 'Engine did not finish normally')
    require(launch['pid'] == parent['lane_wrapper_pid']
            and complete['pid'] == parent['pid']
            and engine['parent_pid'] == parent['pid']
            and end['pid'] == engine['pid'], 'Process identity mismatch')
    require(timer['pid'] == read(stage / 'ROOT_2H_NEXT.json')['pid'], 'Wrong timer')
    host = Path(__file__).with_name('run-native-work-replay.py')
    require(sha(host) == parent['runner_sha256'], 'Diagnostic host changed')
    spec = importlib.util.spec_from_file_location('diagnostic_host', host)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.verify(stage, st)
    admission = read(stage / 'ADMISSION.json')
    original_admission = args.admission_input.resolve()
    go = read(stage / 'ROOT_GO.json')
    require(started['admission_sha256'] == go['admission_sha256'] == sha(original_admission)
            and admission == read(original_admission)
            and go['stage_sha256'] == stage_sha and go['parent_pid'] == parent['pid']
            and admission['stage_sha256'] == stage_sha
            and admission['workers'] == started['workers'] == 2, 'Admission mismatch')
    prefix = [str(stage / 'lib/ld-linux-x86-64.so.2'), '--inhibit-cache',
              '--library-path', str(stage / 'lib')]
    expected_argv = prefix + [str(stage / 'bin/mtg'), '--batch', 'manifest.json',
                             '--threads', '2', '--gate-probe', '--game-log-dir', 'wins']
    require(started['argv'] == engine['argv'] == expected_argv, 'Engine argv mismatch')
    require(started['env'] == dict(
        MTG_HEURISTIC_DEFAULTS_FILE=str(stage / 'src/ai/data/heuristic_defaults.env'),
        MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1', MTG_ESC_SKIP_LOG='1',
        MTG_RSS_CAP_GB='6', MTG_MEM_BUDGET_MB='8192'), 'Runtime environment mismatch')
    loader = read(stage / 'LOADER_CHECK.json')
    require(loader['exit_code'] == 0 and not loader['stderr'].strip()
            and loader['parent_pid'] == parent['pid']
            and loader['argv'] == prefix + ['--list', str(stage / 'bin/mtg')],
            'Loader receipt mismatch')
    require(len(loader['resolved']) == len(set(loader['resolved']))
            and set(loader['resolved']) == {
                str(stage / name) for name in st['pins'] if name.startswith('lib/')},
            'Incomplete pinned loader closure')
    require(started['actual_nproc'] == admission['actual_nproc'] == st['affinity_cpus'] == 32,
            'Affinity/default memory geometry changed')
    out = (stage / 'batch.stdout').read_text()
    err = (stage / 'batch.stderr').read_text()
    require(len(re.findall(r'^=== BATCH done \(2 jobs, 2 games\) ===$', out, re.M)) == 1
            and '=== GATE PROBE ===' in out, 'Incomplete diagnostic batch')
    require(re.findall(r'^\[batch\] workers=(\d+) ', err, re.M) == ['2'], 'Wrong workers')
    require(len(re.findall(r'^\[batch\] mem: total=\d+MB budget=8192MB workers=32 -> ', err, re.M)) == 1,
            'Memory-budget worker geometry changed')
    for token in ('tt_cap=349525/table', 'fsl_pool=819MB', 'fsl_cap=2000000', 'plan_cache=512MB', 'rss_cap=6.00G'):
        require(token in err, 'Derived cache setting changed: ' + token)
    require(not re.search(r'SWALLOWED:|terminate called|std::bad_alloc|MEMORY.*ABORT', err),
            'Diagnostic runtime failure')
    summaries = re.findall(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) '
                          r'ms=(\d+) units=(\d+) cpu=(\d+)(?: .*)?$', out, re.M)
    records = {row[0]: row[1:] for row in summaries}
    jobs = read(stage / 'manifest.json')['jobs']
    require(len(records) == len(summaries) == len(jobs) == 2, 'Wrong summary count')
    gdg = re.findall(r'\[gdg\] job=(\S+) gi=(\d+) wt=(-?\d+) '
                     r'dg=([0-9a-f]{16}) u=(\d+)(?=\n|$)', err)
    wins = re.findall(r'\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)(?=\n|$)', err)
    require(len(gdg) == len(wins) == err.count('[gdg] job=')
            == err.count('[win] job=') == 2, 'Wrong physical record count')
    physical = []
    cost = read(Path(st['cost_stage']) / 'comparison.json')
    for job in jobs:
        name = job['name']
        expected = st['selected_physical_games'][name]
        require(job['seed'] == expected['physical_seed']
                and job['game_index'] == expected['game_index'] and job['games'] == 1,
                'Selected physical identity changed')
        require(expected in cost['physical_outcomes'], 'Selection absent from qualified cost')
        require(all(job['flags'].values()) and len(job['flags']) == 4, 'Policy changed')
        settings = re.findall(r'^\[play\] ' + re.escape(name)
            + r' depth=5 budget=20ms source=(\S+) provider=Cantrips$', err, re.M)
        require(settings == ['default(depth)+cli(budget)'], 'Wrong effective play settings/source')
        saved = {}
        for extension, fields in (('wins', 3), ('units', 2)):
            saved[extension] = saved_row(stage / 'wins' / f'{name}.{extension}',
                                         fields, job['game_index'])
        wt, digest = int(saved['wins'][0]), saved['wins'][1]
        units = int(saved['units'][0])
        # A complete diagnostic may reproduce or differ from its native32 baseline.
        # Preserve differences; qualification certifies records, never their equality.
        differences = {field: {'native32': expected[field], 'replay': value}
                       for field, value in (('turn', wt), ('digest', digest), ('units', units))
                       if expected[field] != value}
        require((name, str(job['game_index']), str(wt), digest, str(units)) in gdg
                and (name, str(job['game_index']), str(wt)) in wins, 'Stream identity mismatch')
        played, average, folded, ms, total_units, cpu = records[name]
        require(int(played) == 1 and float(average) == (wt if wt > 0 else 9)
                and folded == fold(digest) and int(total_units) == units
                and int(ms) > 0 and int(cpu) > 0, 'Aggregate mismatch')
        physical.append(dict(name=name, seed=job['seed'], game_index=job['game_index'],
                             turn=wt, digest=digest, units=units, original_job=expected['job'],
                             native32_differences=differences))
    require(not list((stage / 'wins').glob('*.partial')), 'Persisted partials remain')
    expected_files = {f'{job["name"]}.{extension}' for job in jobs
                      for extension in ('wins', 'units')}
    require({path.name for path in (stage / 'wins').iterdir()
             if not path.name.endswith('.abandoned')} == expected_files,
            'Unexpected persisted outcome inventory')
    require(not any(line.strip() and not line.startswith('#')
            for path in (stage / 'wins').glob('*.abandoned')
            for line in path.read_text().splitlines()), 'Abandoned diagnostic games')
    module.verify(stage, st)
    pins = {str(p.relative_to(stage)): sha(p) for p in stage.rglob('*') if p.is_file()}
    pins[str(original_admission)] = sha(original_admission)
    pins[str(Path(__file__).resolve())] = sha(Path(__file__))
    result = dict(status='TWO_TARGET_NATIVE_REPLAY_NORMAL_COMPLETION_DIFFERENCES_RETAINED',
                  utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  stage_sha256=stage_sha, source_tree=st['source_tree'], test_tree=st['test_tree'],
                  physical_outcomes=physical, final_pins=pins,
                  scope='Fresh-process two-target diagnostic only; original worker history is not reconstructed. '
                        'All differences retained. No cost, quality, profile or adoption certificate.')
    with (stage / 'qualified.json').open('x') as output:
        output.write(json.dumps(result, indent=2, sort_keys=True) + '\n')
    print(json.dumps({key: value for key, value in result.items() if key != 'final_pins'}, indent=2))


if __name__ == '__main__':
    main()
