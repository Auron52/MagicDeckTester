#!/usr/bin/env python3
"""Preliminary searched PLAY-cost probe. Authoring is not execution or admission.

stage never executes the engine. run is a separately admitted ROOT action.
compare requires normal engine and launcher exits plus complete physical outcomes.
"""
import argparse
import datetime
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import socket
import subprocess
import time

PRIMARY = Path('/workspaces/MagicDeckTester')
BASELINE = PRIMARY / 'build/scratch/cantrips-analysis-20261222/baseline-profile'
METRIC = 'searched_depth_budget_pooled_seeds_v2'
CANDIDATE = [('cantrips', 3, 2002, 100, 10),
             ('cantrips', 5, 2002, 500, 20),
             ('cantrips', 5, 3003, 500, 20),
             ('cantrips2hg', 5, 2002, 150, 20)]
REFERENCE = [('hinata', 3, 2002, 75, 10),
             ('hinata', 5, 2002, 150, 30),
             ('hinata', 5, 3003, 150, 30),
             ('hinata2hg', 5, 2002, 75, 30)]
SCOPE = ('PRELIMINARY searched-cost-only probe, all relevant FULL proposed Cantrips '
         'regression searched rows and actual Hinata searched rows. d0 and budget0 '
         'omitted entirely; totals below are searched-subset totals, not tier totals. '
         'No suite membership, cache update, GT acceptance, policy adoption, full '
         'quality, final profile or overall convergence certificate.')


def require(ok, detail):
    if not ok:
        raise RuntimeError(detail)


def sha(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    # Exclusive creation: never overwrite a run or its previous evidence.
    with Path(path).open('x') as f:
        f.write(json.dumps(value, indent=2, sort_keys=True) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args], text=True).strip()


def verify_pins(pins, root=None):
    require(bool(pins), 'Empty input pins are not qualification')
    for rel, expected in pins.items():
        path = Path(rel) if root is None else root / rel
        require(path.is_file() and sha(path) == expected, f'Pin mismatch: {path}')


def tree_files(root):
    files = {}
    for path in sorted(root.rglob('*')):
        require(not path.is_symlink(), f'Explicit regular-file apparatus required: {path}')
        if path.is_file():
            files[str(path.relative_to(root))] = sha(path)
    require(bool(files), f'Empty directory: {root}')
    return files


def library_resolution(binary):
    # ldd resolves the actual DT_NEEDED paths, rather than assuming a system path.
    env = {k: v for k, v in os.environ.items() if not k.startswith(('LD_', 'MTG_', 'PGO_'))}
    text = subprocess.check_output(['ldd', str(binary)], text=True, env=env)
    require('not found' not in text, 'Unresolved dynamic library')
    paths = {}
    for line in text.splitlines():
        match = re.search(r'=> (/\S+) \(', line) or re.match(r'\s*(/\S+) \(', line)
        if match:
            path = Path(match[1]).resolve()
            paths[str(path)] = sha(path)
    require(bool(paths), 'No dynamic-library pins; this recipe expects Linux dynamic PGO')
    return {'ldd': text, 'pins': paths}


def receipt(spec, name):
    item = spec[name]
    path = Path(item['path']).resolve()
    require(sha(path) == item['sha256'], f'{name} receipt hash mismatch')
    value = read(path)
    require(value['source_tree'] == spec['source_tree'], f'{name}: wrong source')
    for key, expected in item['expect'].items():
        actual = value
        for part in key.split('.'):
            actual = actual[part]
        require(actual == expected, f'{name}: {key} does not match')
    # Pin sets are real receipt mappings, not just a free-form qualification label.
    for pinset in item.get('pin_sets', []):
        mapping = value
        for part in pinset['field'].split('.'):
            mapping = mapping[part]
        verify_pins(mapping, Path(pinset['root']).resolve())
    return path, value


def jobs_for(flags):
    jobs, shapes = [], {}
    # Interleave comparable row positions; all games enter ONE scheduler/pool.
    for pair in zip(CANDIDATE, REFERENCE):
        for key, depth, seed, games, budget in pair:
            stem = 'Cantrips' if key.startswith('cantrips') else 'Hinata'
            name = f'{key}_regression_d{depth}_s{seed}'
            job = dict(name=name, deck=f'decks/{stem}/{stem}.cod',
                       profile=f'decks/{stem}/{stem}.profile.json', games=games,
                       seed=seed, game_index=0, max_turns=8, budget_ms=budget,
                       weight=depth * 1000 + budget if stem == 'Hinata' else 0,
                       starting_life=30 if key.endswith('2hg') else 20,
                       opponent_heads=2 if key.endswith('2hg') else 1,
                       same_seed_inflight=0)
            if depth != 5:
                job.update(depth=depth, ignore_play_profile=True)
            # Mirror regression.sh: d5 omits depth and lets the attached apparatus
            # choose it. compare refuses if the actual resolution is not d5.
            if stem == 'Cantrips':
                job['flags'] = flags
            jobs.append(job)
            shapes[name] = dict(deck=key, depth=depth, budget_ms=budget,
                                expected_provider=stem)
    return {'jobs': jobs}, shapes


def stage(spec_path, dest):
    spec_path, dest = spec_path.resolve(), dest.resolve()
    require(not dest.exists(), 'Stage already exists; choose a NEW destination')
    spec = read(spec_path)
    root = Path(spec['source_root']).resolve()
    require(git(root, 'rev-parse', 'HEAD:src') == spec['source_tree'], 'Current source differs')
    require(git(root, 'rev-parse', 'HEAD:test') == spec['test_tree'], 'Current functional-test tree differs')
    require(not git(root, 'status', '--porcelain', '--untracked-files=no'), 'Tracked checkout must be clean')
    pgo_path, pgo = receipt(spec, 'pgo_qualification')
    func_path, func = receipt(spec, 'functional_qualification')
    require(pgo.get('normal_rc') == 0, 'PGO requires actual normal_rc=0')
    require(func.get('all_checks_passed') is True and func['test_tree'] == spec['test_tree'],
            'Current exact-source functional qualification is not green')
    require(bool(spec['pgo_qualification'].get('pin_sets')), 'PGO receipt input-pin set required')
    binary = root / 'build/PGO/mtg'
    require((root / 'build/PGO/SRC_TREE').read_text().strip() == spec['source_tree'], 'PGO stamp stale')
    require(sha(binary) == pgo['pins']['build/PGO/mtg'] == spec['binary_sha256'], 'Unqualified PGO binary')
    for rel in ('src/cards/data/cards.json', 'src/ai/data/heuristic_defaults.env',
                'build/PGO/SRC_TREE', 'build.sh', 'scripts/build_pgo.sh'):
        require(pgo['pins'][rel] == sha(root / rel), f'PGO qualification missing/stale {rel}')
    verify_pins(spec['input_pins'])
    apparatus = {k: Path(v).resolve() for k, v in spec['apparatus_dirs'].items()}
    require(set(apparatus) == {'Cantrips', 'Hinata'}, 'Need both actual apparatus directories')
    for stem, folder in apparatus.items():
        require((folder / f'{stem}.profile.json').is_file(), f'Missing {stem} profile')
    for rel in ('Hinata.cod', 'Hinata.profile.json', 'Hinata.value.json',
                'Hinata.keepmodel.exhaustive.profile.json.gz'):
        require((apparatus['Hinata'] / rel).is_file(), f'Actual shipped Hinata apparatus missing {rel}')
    shipped = PRIMARY / 'decks/Hinata'
    require(tree_files(apparatus['Hinata']) == tree_files(shipped), 'Hinata must preserve entire shipped apparatus')
    candidate_cod = root / 'decks/Cantrips/Cantrips.cod'
    require(sha(apparatus['Cantrips'] / 'Cantrips.cod') == sha(candidate_cod), 'Profile/list pairing changed')
    # A pre-final probe uses the earlier common baseline unless caller explicitly
    # switches to a subsequently qualified final apparatus and pins its receipt.
    if not spec['profile_is_final']:
        require(apparatus['Cantrips'] == (BASELINE / 'decks/Cantrips').resolve(), 'Use declared common baseline apparatus')
        baseline_receipt = read(BASELINE / 'receipt.json')
        require(baseline_receipt['status'] == 'BASELINE_PROFILE_STAGE_ONLY', 'Wrong baseline profile receipt')
        verify_pins(baseline_receipt['pins'], BASELINE)
        require(spec['input_pins'].get(str(BASELINE / 'receipt.json')) == sha(BASELINE / 'receipt.json'),
                'Pin the earlier baseline receipt explicitly')
    else:
        require(bool(spec.get('final_profile_qualification')), 'Final profile requires explicit qualification receipt')
        receipt(spec, 'final_profile_qualification')
    header = (root / 'src/ai/HeuristicArm.h').read_text()
    known = set(re.findall(r'"(MTG_CANTRIPS_[A-Z0-9_]+)"', header))
    flags = spec['candidate_flags']
    require(bool(known) and set(flags) == known, f'Explicit snapshot ALL current Cantrips levers: {sorted(known)}')
    require(all(type(v) is bool for v in flags.values()), 'Manifest flags must be booleans')
    require(spec['rss_cap_gb'] > 0 and spec['mem_budget_mb'] > 0 and spec['min_available_gib'] > 0,
            'Explicit positive memory settings required')
    lib = library_resolution(binary)
    if spec['jemalloc_required']:
        require(any('jemalloc' in p for p in lib['pins']), 'Qualified jemalloc library missing')
    origin = dict(spec['input_pins'])
    origin[str(spec_path)] = sha(spec_path)
    origin[str(pgo_path)] = sha(pgo_path)
    origin[str(func_path)] = sha(func_path)
    for rel in git(root, 'ls-files', 'src', 'test').splitlines():
        origin[str(root / rel)] = sha(root / rel)
    for rel, expected in pgo['pins'].items():
        origin[str(root / rel)] = expected
    for folder in apparatus.values():
        origin.update({str(folder / rel): expected for rel, expected in tree_files(folder).items()})
    origin.update(lib['pins'])
    verify_pins(origin)
    dest.mkdir(parents=True)
    for stem, folder in apparatus.items():
        shutil.copytree(folder, dest / 'decks' / stem)
    for src, rel in ((binary, 'bin/mtg'),
                     (root / 'src/cards/data/cards.json', 'src/cards/data/cards.json'),
                     (root / 'src/ai/data/heuristic_defaults.env', 'src/ai/data/heuristic_defaults.env'),
                     (pgo_path, 'receipts/qualified-pgo.json'),
                     (func_path, 'receipts/qualified-functional.json'),
                     (spec_path, 'receipts/input.json'),
                     (PRIMARY / 'scripts/suite_gate.py', 'receipts/suite_gate.snapshot.py'),
                     (PRIMARY / 'test/regression_cases.sh', 'receipts/regression_cases.snapshot.sh'),
                     (PRIMARY / 'build/scratch/cantrips-analysis-20261222/provisional-suite-entry.json', 'receipts/proposed-rows.json'),
                     (Path(__file__).resolve(), 'driver.py')):
        target = dest / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, target)
    # Copy the resolved jemalloc beside the binary and pin all system libraries
    # too; no inherited LD_PRELOAD/LD_LIBRARY_PATH can alter resolution.
    jemalloc = [p for p in lib['pins'] if 'jemalloc' in p]
    require(len(jemalloc) <= 1, 'Ambiguous jemalloc resolution')
    if jemalloc:
        (dest / 'lib').mkdir()
        shutil.copy2(jemalloc[0], dest / 'lib' / 'libjemalloc.so.2')
    manifest, shapes = jobs_for(flags)
    write(dest / 'manifest.json', manifest)
    # Refuse drift in either the actual reference rows or proposed FULL matrix.
    cases = (dest / 'receipts/regression_cases.snapshot.sh').read_text()
    block = re.search(r'REGRESSION_CASES=\((.*?)\n\)', cases, re.S).group(1)
    actual = [tuple([m[0]] + [int(x) for x in m[1:]]) for m in
              re.findall(r'^\s*"(hinata(?:2hg)?)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)"', block, re.M)]
    require([r for r in actual if r[1] > 0 and r[4] > 0] == REFERENCE, 'Actual Hinata searched rows changed')
    proposed = read(dest / 'receipts/proposed-rows.json')['tiers']['regression']['rows']
    require([tuple(r) for r in proposed if r[1] > 0 and r[4] > 0] == CANDIDATE, 'Proposed FULL rows changed')
    staged = dict(status='STAGED_NOT_STARTED', utc=utc(), source_tree=spec['source_tree'],
                  test_tree=spec['test_tree'], profile_is_final=spec['profile_is_final'],
                  binary_sha256=sha(binary), candidate_flags=flags, scope=SCOPE,
                  library_resolution=lib, origin_pins=origin, shapes=shapes,
                  apparatus_files={k: tree_files(v) for k, v in apparatus.items()},
                  input_directory_files={k: tree_files(dest / k) for k in ('bin', 'src', 'receipts', 'lib')
                                         if (dest / k).is_dir()},
                  runner_memory={k: spec[k] for k in ('rss_cap_gb', 'mem_budget_mb', 'min_available_gib')},
                  pins=tree_files(dest), overall_certificate=False)
    write(dest / 'STAGED.json', staged)
    verify_pins(origin)
    print(json.dumps({k: v for k, v in staged.items() if k not in ('pins', 'origin_pins', 'apparatus_files')}, indent=2))


def verify_stage(dest):
    st = read(dest / 'STAGED.json')
    verify_pins(st['pins'], dest)
    verify_pins(st['origin_pins'])
    require(sha(Path(__file__).resolve()) == st['pins']['driver.py'], 'Execute the pinned staging driver')
    for stem, expected in st['apparatus_files'].items():
        require(tree_files(dest / 'decks' / stem) == expected, f'{stem} sibling presence changed')
    for directory in ('bin', 'src', 'receipts', 'lib'):
        expected = st['input_directory_files'].get(directory)
        require((dest / directory).is_dir() == (expected is not None), f'Input directory presence changed: {directory}')
        if expected is not None:
            require(tree_files(dest / directory) == expected, f'Input inventory changed: {directory}')
    return st


def tail_process_identity(pid):
    require(type(pid) is int and pid > 0, 'Tail PID must be a positive integer')
    path = Path('/proc') / str(pid)
    fields = (path / 'stat').read_text().rsplit(')', 1)[1].split()
    require(fields[0] != 'Z', f'Tail PID is a zombie; ROOT must reapprove: {pid}')
    return dict(pid=pid, start_time_ticks=int(fields[19]), cmdline_sha256=sha(path / 'cmdline'))


def tail_cpu_ticks(pid):
    rows = {}
    for path in (Path('/proc') / str(pid) / 'task').glob('*/stat'):
        try:
            fields = path.read_text().rsplit(')', 1)[1].split()
            rows[path.parent.name] = int(fields[11]) + int(fields[12])
        except FileNotFoundError:
            pass
    require(bool(rows), f'Tail PID has no live task sample: {pid}')
    return rows


def admit_measured_tail(dest, st, adm, workers, admission_path):
    # This is an explicit ROOT exception to the two-standard-lock route.
    # ROOT retains responsibility for complete host-load/timer/backup coverage.
    require(adm['held_lock_paths'] == [], 'Measured-tail route must not claim ROOT holds old standard locks')
    approval = adm['tail_approval']
    require(approval['approved_by'] == '/root'
            and approval['next_stage'] == 'early_play_cost_1700_one_pool_nproc'
            and approval['stage_sha256'] == sha(dest / 'STAGED.json')
            and approval['workers'] == workers
            and approval['all_actual_heavy_and_tail_processes_covered'] is True,
            'ROOT must explicitly approve this exact next stage and ALL actual concurrent load')
    require(bool(approval['root_observed_utc']) and bool(approval['root_process_coverage_evidence']),
            'Fresh ROOT all-load coverage audit required')
    require(approval['root_sample_seconds'] > 0
            and 0 <= approval['root_combined_cpu_cores'] <= workers / 2
            and approval['root_available_gib'] >= st['runner_memory']['min_available_gib'],
            'ROOT approval must contain an actual safe combined CPU/RAM sample')
    expected = approval['existing_processes']
    require(expected and len({p['pid'] for p in expected}) == len(expected), 'Identify every actual heavy/tail PID once')
    require(all(tail_process_identity(p['pid']) == p for p in expected), 'Stale/reused/incomplete tail PID identity')
    # Keep this descriptor in run() through engine.wait(), final pins and runner
    # completion. Never touch or claim ownership of either existing standard lock.
    ownership_path = PRIMARY / 'build/cantrips-early-play-cost-tail.lock'
    ownership = ownership_path.open('a')
    fcntl.flock(ownership, fcntl.LOCK_EX | fcntl.LOCK_NB)
    before = {p['pid']: tail_cpu_ticks(p['pid']) for p in expected}
    begin = time.monotonic(); sample_utc = utc(); time.sleep(2)
    elapsed = time.monotonic() - begin; hz = os.sysconf('SC_CLK_TCK')
    sampled = {str(p['pid']): sum(max(0, v - before[p['pid']].get(k, v))
               for k, v in tail_cpu_ticks(p['pid']).items()) / hz / elapsed for p in expected}
    require(all(tail_process_identity(p['pid']) == p for p in expected), 'Tail identity changed; ROOT must reapprove')
    require(sum(sampled.values()) <= workers / 2, 'Existing combined actual CPU exceeds half fresh affinity')
    memory = dict((k, int(v.split()[0])) for k, v in
                  (line.split(':', 1) for line in Path('/proc/meminfo').read_text().splitlines()))
    available_gib = memory['MemAvailable'] / 1024 ** 2
    require(available_gib >= st['runner_memory']['min_available_gib'], 'Measured-tail RAM is unsafe')
    write(dest / 'TAIL_ADMISSION.json', dict(route='measured_tail', utc=utc(),
          stage_sha256=sha(dest / 'STAGED.json'), admission_sha256=sha(admission_path),
          workers=workers, ownership_lock_path=str(ownership_path), existing_processes=expected,
          sample_started_utc=sample_utc, sample_seconds=elapsed, cpu_cores_by_pid=sampled,
          combined_cpu_cores=sum(sampled.values()), available_gib=available_gib,
          measurement_scope='Actual same-binary/box/pooled-run cost with explicitly approved concurrent tails; not isolated wall time. Final suite admission separate.'))
    return ownership


def run(dest, admission_path):
    st = verify_stage(dest)
    require(not (dest / 'STARTED.json').exists(), 'Never reuse/rerun a cost stage')
    adm = read(admission_path)
    workers = int(subprocess.check_output(['nproc'], text=True).strip())
    require(adm['admitted'] is True and adm['owner'] == '/root', 'ROOT admission required')
    require(adm['stage_sha256'] == sha(dest / 'STAGED.json'), 'Admission for different stage')
    require(adm['workers'] == workers, 'Admission must use fresh nproc')
    for key in ('completion_waiter_evidence', 'separate_two_hour_timer_evidence', 'ownership_timer_evidence',
                'box_load_evidence', 'same_type_backup'):
        require(bool(adm[key]), f'ROOT must record {key}')
    # Missing route preserves the original ordinary ROOT-held-lock admission.
    route = adm.get('route', 'ordinary')
    tail_ownership = None
    if route == 'ordinary':
        expected_locks = [str(PRIMARY / 'build/cantrips-next-big.lock'),
                          str(PRIMARY / 'build/cantrips-tail-next-big.lock')]
        require(adm['held_lock_paths'] == expected_locks, 'Acquire BOTH big-run locks in ROOT parent')
        for lock in expected_locks:
            with open(lock, 'a') as f:
                try:
                    fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
                except BlockingIOError:
                    pass
                else:
                    raise RuntimeError(f'ROOT parent does not hold required lock: {lock}')
    else:
        require(route == 'measured_tail', 'Unknown admission route; no automatic lock bypass')
        tail_ownership = admit_measured_tail(dest, st, adm, workers, admission_path)
    mem = dict((k, int(v.split()[0])) for k, v in
               (line.split(':', 1) for line in Path('/proc/meminfo').read_text().splitlines()))
    require(mem['MemAvailable'] / 1024 ** 2 >= st['runner_memory']['min_available_gib'], 'Insufficient available memory')
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('MTG_', 'DOCTEST_', 'PGO_', 'LD_', 'MALLOC_', 'GLIBC_TUNABLES'))}
    env.update(MTG_HEURISTIC_DEFAULTS_FILE=str(dest / 'src/ai/data/heuristic_defaults.env'),
               MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1', MTG_ESC_SKIP_LOG='1',
               MTG_RSS_CAP_GB=str(st['runner_memory']['rss_cap_gb']),
               MTG_MEM_BUDGET_MB=str(st['runner_memory']['mem_budget_mb']))
    if (dest / 'lib').is_dir():
        env['LD_LIBRARY_PATH'] = str(dest / 'lib')
    argv = [str(dest / 'bin/mtg'), '--batch', 'manifest.json', '--threads', str(workers),
            '--gate-probe', '--game-log-dir', 'wins']
    started = dict(utc=utc(), pid=os.getpid(), hostname=socket.gethostname(), workers=workers,
                   argv=argv, env={k: v for k, v in env.items() if k.startswith(('MTG_', 'LD_'))},
                   stage_sha256=sha(dest / 'STAGED.json'), admission_sha256=sha(admission_path),
                   memory_kib=mem, proc_loadavg=Path('/proc/loadavg').read_text(), scope=SCOPE)
    shutil.copy2(admission_path, dest / 'ADMISSION.json')
    write(dest / 'STARTED.json', started)
    (dest / 'wins').mkdir()
    begin = time.monotonic()
    with (dest / 'batch.stdout').open('x') as stdout, (dest / 'batch.stderr').open('x') as stderr:
        child = subprocess.Popen(argv, cwd=dest, env=env, stdout=stdout, stderr=stderr)
        write(dest / 'ENGINE_STARTED.json', dict(pid=child.pid, parent_pid=os.getpid(), utc=utc(), argv=argv))
        rc = child.wait()
    # An actual Popen.wait return is necessary; a wrapper's stale rc file is insufficient.
    write(dest / 'ENGINE_EXIT.json', dict(exit_code=rc, pid=child.pid, utc=utc(),
                                         wall_seconds=time.monotonic() - begin, normal_exit=rc >= 0))
    verify_stage(dest)
    write(dest / 'RUNNER_COMPLETE.json', dict(status='NORMAL_LAUNCHER_COMPLETION', exit_code=rc,
          utc=utc(), stage_sha256=sha(dest / 'STAGED.json'),
          output_pins={rel: sha(dest / rel) for rel in ('STARTED.json', 'ENGINE_STARTED.json',
                       'ENGINE_EXIT.json', 'batch.stdout', 'batch.stderr', 'ADMISSION.json')}))
    raise SystemExit(rc if rc >= 0 else 1)


def fold_case(digests):
    value = 1469598103934665603
    for digest in digests:
        for octet in int(digest, 16).to_bytes(8, 'little'):
            value = ((value ^ octet) * 1099511628211) & ((1 << 64) - 1)
    return f'{value:016x}'


def compare(dest, launcher_exit):
    st = verify_stage(dest)
    started = read(dest / 'STARTED.json')
    engine = read(dest / 'ENGINE_EXIT.json')
    runner = read(dest / 'RUNNER_COMPLETE.json')
    require(engine['normal_exit'] is True and engine['exit_code'] == 0, 'Engine did not exit normally 0')
    require(runner['exit_code'] == 0, 'Runner did not finish normally 0')
    verify_pins(runner['output_pins'], dest)
    launch = read(launcher_exit)
    require(launch['exit_code'] == 0 and launch['stage_sha256'] == sha(dest / 'STAGED.json'),
            'ROOT must supply actual completed launcher-process exit0 receipt bound to this stage')
    require(started['stage_sha256'] == sha(dest / 'STAGED.json'), 'Wrong runtime stage')
    require(sha(dest / 'ADMISSION.json') == started['admission_sha256'], 'Admission changed')
    require(read(dest / 'ADMISSION.json')['workers'] == started['workers'], 'Admission worker mismatch')
    require(started['argv'] == [str(dest / 'bin/mtg'), '--batch', 'manifest.json', '--threads',
                               str(started['workers']), '--gate-probe', '--game-log-dir', 'wins'],
            'Runtime argv mismatch')
    expected_env = dict(MTG_HEURISTIC_DEFAULTS_FILE=str(dest / 'src/ai/data/heuristic_defaults.env'),
                        MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1', MTG_ESC_SKIP_LOG='1',
                        MTG_RSS_CAP_GB=str(st['runner_memory']['rss_cap_gb']),
                        MTG_MEM_BUDGET_MB=str(st['runner_memory']['mem_budget_mb']))
    if (dest / 'lib').is_dir():
        expected_env['LD_LIBRARY_PATH'] = str(dest / 'lib')
    require(started['env'] == expected_env, 'Runtime environment/settings mismatch')
    manifest = read(dest / 'manifest.json')
    expected_manifest, shapes = jobs_for(st['candidate_flags'])
    require(manifest == expected_manifest and shapes == st['shapes'], 'Settings/rows drifted')
    out, err = ((dest / name).read_text() for name in ('batch.stdout', 'batch.stderr'))
    require(len(re.findall(r'^=== BATCH done \(8 jobs, 1700 games\) ===$', out, re.M)) == 1, 'Incomplete batch')
    require('=== GATE PROBE ===' in out, 'Gate probe missing')
    require(not re.search(r'SWALLOWED:|terminate called|std::bad_alloc|MEMORY.*ABORT', err), 'Runtime health failure')
    actual_workers = re.findall(r'^\[batch\] workers=(\d+) ', err, re.M)
    require(actual_workers == [str(started['workers'])], 'Actual workers differ from fresh nproc')
    records = {}
    for match in re.finditer(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)(?: .*)?$', out, re.M):
        name, n, avg, digest, ms, units, cpu = match.groups()
        require(name not in records, f'Duplicate result {name}')
        records[name] = dict(played=int(n), average=float(avg), digest=digest,
                             core_ms=int(ms), units=int(units), cpu_ms=int(cpu))
    require(set(records) == {j['name'] for j in manifest['jobs']}, 'Missing/extra results')
    all_gdg, all_win = {}, {}
    # Heartbeat uses a carriage-return progress line; a valid atomic fprintf
    # can follow that prefix on the same line. Match each complete record's
    # tag through newline and still account for EVERY tag below.
    for name, gi, wt, dg, units in re.findall(r'\[gdg\] job=(\S+) gi=(\d+) wt=(-?\d+) dg=([0-9a-f]{16}) u=(\d+)(?=\n|$)', err):
        require((name, int(gi)) not in all_gdg, 'Duplicate gdg physical outcome')
        all_gdg[name, int(gi)] = (int(wt), dg, int(units))
    for name, gi, wt in re.findall(r'\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)(?=\n|$)', err):
        require((name, int(gi)) not in all_win, 'Duplicate win physical outcome')
        all_win[name, int(gi)] = int(wt)
    require(err.count('[gdg] job=') == len(all_gdg) and err.count('[win] job=') == len(all_win),
            'Malformed per-game records')
    physical, expected_keys, pooled = [], set(), {}
    for job in manifest['jobs']:
        name, n = job['name'], job['games']
        shape = shapes[name]
        settings = re.findall(r'^\[play\] ' + re.escape(name) + r' depth=(\d+) budget=(\d+)ms source=(\S+) provider=(\S+)(.*)$', err, re.M)
        require(len(settings) == 1, f'Missing/duplicate effective settings {name}')
        depth, budget, source, provider, tail = settings[0]
        require((int(depth), int(budget), provider) == (shape['depth'], shape['budget_ms'], shape['expected_provider']) and not tail,
                f'Unexpected play settings/provider for {name}: {settings}')
        wins, units = {}, {}
        for ext, rows, fields in (('wins', wins, 3), ('units', units, 2)):
            for line in (dest / 'wins' / f'{name}.{ext}').read_text().splitlines():
                if not line.strip() or line.startswith('#'):
                    continue
                parts = line.split()
                require(len(parts) == fields, f'Malformed {ext} row')
                gi = int(parts[0])
                require(gi not in rows, f'Duplicate {ext} gi')
                rows[gi] = (int(parts[1]), parts[2]) if ext == 'wins' else int(parts[1])
        require(set(wins) == set(units) == set(range(n)), f'Physical identity coverage incomplete {name}')
        for gi, (wt, digest) in sorted(wins.items()):
            require(wt == -1 or 1 <= wt <= job['max_turns'], 'Invalid win turn')
            require(re.fullmatch('[0-9a-f]{16}', digest) is not None and units[gi] >= 0, 'Invalid digest/units')
            expected_keys.add((name, gi))
            require(all_gdg.get((name, gi)) == (wt, digest, units[gi]) and all_win.get((name, gi)) == wt,
                    f'gdg/win/wins/units disagreement {name}/{gi}')
            physical.append(dict(job=name, deck=shape['deck'], game_index=gi,
                                 physical_seed=job['seed'] + gi, turn=wt, digest=digest, units=units[gi]))
        result = records[name]
        require(result['played'] == n and result['units'] == sum(units.values()), 'Count/work total mismatch')
        require(abs(sum(wt if wt > 0 else 9 for wt, _ in wins.values()) / n - result['average']) <= 0.000051,
                'Loss-penalized average mismatch')
        require(result['digest'] == fold_case(wins[i][1] for i in range(n)), 'Case digest mismatch')
        require(result['core_ms'] > 0 and result['cpu_ms'] > 0, 'Missing actual timing')
        result['effective_play_source'] = source
        key = f"{shape['deck']}_regression_d{shape['depth']}_b{shape['budget_ms']}"
        cell = pooled.setdefault(key, dict(games=0, core_ms=0, units=0, cpu_ms=0, jobs=[]))
        for total, field in (('games', 'played'), ('core_ms', 'core_ms'), ('units', 'units'), ('cpu_ms', 'cpu_ms')):
            cell[total] += result[field]
        cell['jobs'].append(name)
    require(set(all_gdg) == set(all_win) == expected_keys and len(physical) == 1700, 'Extra/missing physical logs')
    require(not list((dest / 'wins').glob('*.partial')), 'Incomplete persisted partials')
    for abandoned in (dest / 'wins').glob('*.abandoned'):
        require(not any(line.strip() and not line.startswith('#') for line in abandoned.read_text().splitlines()), 'Abandoned games')
    for cell in pooled.values():
        cell['core_ms_per_game'] = cell['core_ms'] / cell['games']
    decks = {}
    for deck in ('cantrips', 'hinata'):
        cells = {k: v for k, v in pooled.items() if k.startswith(deck)}
        worst = max(cells, key=lambda k: cells[k]['core_ms_per_game'])
        decks[deck] = dict(cost_per_game_ms=round(cells[worst]['core_ms_per_game'], 4),
                           worst_case=worst, searched_subset_core_ms=sum(c['core_ms'] for c in cells.values()),
                           searched_subset_games=sum(c['games'] for c in cells.values()))
    cand, ref = (decks[d]['cost_per_game_ms'] for d in ('cantrips', 'hinata'))
    require(ref > 0, 'Reference timing invalid')
    result = dict(status='PRELIMINARY_ACTUAL_SEARCHED_PLAY_COST', utc=utc(), scope=SCOPE,
                  metric=METRIC, source_tree=st['source_tree'], test_tree=st['test_tree'],
                  profile_is_final=st['profile_is_final'], hostname=started['hostname'], workers=started['workers'],
                  same_binary_sha256=st['binary_sha256'], one_pooled_run=True,
                  decks=decks, pooled_shapes=pooled, jobs=records, physical_outcomes=physical,
                  candidate_over_hinata=cand / ref, multiple=3.0, within_three_times=cand <= 3.0 * ref,
                  preliminary_decision='WITHIN_RANGE_CONTINUE_QUALITY' if cand <= 3.0 * ref else 'OVER_3X_OPTIMIZE_BEFORE_ADMISSION',
                  overall_certificate=False, suite_admitted=False,
                  stage_sha256=sha(dest / 'STAGED.json'), launcher_exit_sha256=sha(launcher_exit),
                  final_pins=tree_files(dest))
    # Recheck immutable apparatus, external source/qualification inputs, and all
    # output bytes immediately before committing the comparison result.
    verify_stage(dest)
    verify_pins(result['final_pins'], dest)
    write(dest / 'comparison.json', result)
    print(json.dumps({k: v for k, v in result.items() if k not in ('physical_outcomes', 'final_pins', 'jobs')}, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='action', required=True)
    p = sub.add_parser('stage'); p.add_argument('input', type=Path); p.add_argument('dest', type=Path)
    p = sub.add_parser('run'); p.add_argument('dest', type=Path); p.add_argument('--admission', type=Path, required=True)
    p = sub.add_parser('compare'); p.add_argument('dest', type=Path); p.add_argument('--launcher-exit', type=Path, required=True)
    args = parser.parse_args()
    if args.action == 'stage':
        stage(args.input, args.dest)
    elif args.action == 'run':
        run(args.dest.resolve(), args.admission.resolve())
    else:
        compare(args.dest.resolve(), args.launcher_exit.resolve())


if __name__ == '__main__':
    main()
