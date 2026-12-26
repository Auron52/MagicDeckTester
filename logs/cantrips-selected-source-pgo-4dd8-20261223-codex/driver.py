#!/usr/bin/env python3
"""Stage, explicitly admit, then qualify a fresh official selected-source PGO.
No command runs automatically. All authoring-time staging/build paths are UNRUN.
"""
import argparse
import datetime
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import shutil
import subprocess
import time

PRIMARY = Path('/workspaces/MagicDeckTester')
BASELINE = PRIMARY / 'build/scratch/cantrips-analysis-20261222/baseline-profile'
EIGHT = ['Hinata', 'Jumbo Cactuar', 'Selesnya Lifegain', 'Eldrazi Displacer Flicker',
         'Accomplished Alchemist', 'Elves', 'Wellwisher Elves', 'Green Stompy']
SCRIPT_PATHS = ['build.sh', 'scripts/build_pgo.sh', 'scripts/pgo_train_manifest.py',
                'scripts/suite_gate.py', 'scripts/deck_registry.py']
SCOPE = ('Fresh selected-source official nine-named-deck PGO/LTO compiler training only: '
         '48 games each/432 total, eight actual deck apparatus unchanged, ninth copied '
         'Cantrips baseline profile with ONLY GENd1b3 overrides. Not quality, PLAY-cost, '
         'suite membership, profile generation, policy adoption or overall convergence.')


def need(ok, message):
    if not ok:
        raise RuntimeError(message)


def sha(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    with Path(path).open('x') as f:
        f.write(json.dumps(value, indent=2, sort_keys=True) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args], text=True).strip()


def pins(paths):
    return {str(p.resolve()): sha(p) for p in paths}


def check(mapping):
    need(bool(mapping), 'Empty pin set')
    for path, value in mapping.items():
        need(Path(path).is_file() and sha(path) == value, f'Pin changed: {path}')


def files(folder):
    return [p for p in sorted(folder.rglob('*')) if p.is_file()]


def sanitized():
    return {k: v for k, v in os.environ.items()
            if not k.startswith(('MTG_', 'PGO_', 'DOCTEST_', 'LD_', 'MALLOC_', 'CMAKE_', 'CCACHE_'))
            and k not in ('CC', 'CXX', 'CFLAGS', 'CXXFLAGS', 'LDFLAGS', 'CPATH',
                          'LIBRARY_PATH', 'MAKEFLAGS', 'NINJAFLAGS', 'GLIBC_TUNABLES')}


def fresh(st):
    root = Path(st['source_root'])
    need(git(root, 'rev-parse', 'HEAD:src') == st['source_tree'], 'Source tree changed')
    need(git(root, 'rev-parse', 'HEAD:test') == st['test_tree'], 'Functional test tree changed')
    need(not git(root, 'status', '--porcelain', '--untracked-files=no'), 'Tracked checkout must stay clean')
    check(st['input_pins'])
    for folder, expected in st['apparatus_inventories'].items():
        need(pins(files(Path(folder))) == expected, f'Apparatus presence/content changed: {folder}')
    need(sha(Path(__file__).resolve()) == st['driver_sha256'], 'Use the staged pinned driver')


def stage(input_path, stage_path):
    spec = read(input_path)
    root, dest = Path(spec['source_root']).resolve(), stage_path.resolve()
    need(not dest.exists(), 'Choose a NEW stage; no overwrite/resume')
    need(git(root, 'rev-parse', 'HEAD:src') == spec['source_tree'], 'Wrong caller source')
    need(git(root, 'rev-parse', 'HEAD:test') == spec['test_tree'], 'Wrong caller test tree')
    need(not git(root, 'status', '--porcelain', '--untracked-files=no'), 'Frozen checkout must be clean')
    qpath = Path(spec['functional_qualification']['path']).resolve()
    need(sha(qpath) == spec['functional_qualification']['sha256'], 'Wrong qualification bytes')
    qualified = read(qpath)
    need(qualified['all_checks_passed'] is True and qualified['source_tree'] == spec['source_tree']
         and qualified['test_tree'] == spec['test_tree'], 'Need current exact-source green qualification')
    need(qualified['status'] == spec['functional_qualification']['status'], 'Unreviewed qualification status')
    check(spec['input_pins'])
    need(set(spec['official_script_pins']) == set(SCRIPT_PATHS), 'Pin all official driver/import scripts')
    for rel, value in spec['official_script_pins'].items():
        need(sha(root / rel) == value, f'Official script differs: {rel}')
    baseline_receipt = read(BASELINE / 'receipt.json')
    need(baseline_receipt['status'] == 'BASELINE_PROFILE_STAGE_ONLY', 'Wrong common profile')
    check({str(BASELINE / rel): value for rel, value in baseline_receipt['pins'].items()})
    actual_cod = root / 'decks/Cantrips/Cantrips.cod'
    common = BASELINE / 'decks/Cantrips'
    need(sha(actual_cod) == sha(common / 'Cantrips.cod'), 'Common profile decklist differs')
    flags = spec['candidate_flags']
    names = set(re.findall(r'"(MTG_CANTRIPS_[A-Z0-9_]+)"', (root / 'src/ai/HeuristicArm.h').read_text()))
    need(names and set(flags) == names and all(type(v) is bool for v in flags.values()),
         f'Explicit boolean values for ALL selected-source Cantrips levers required: {sorted(names)}')
    # Official build_pgo removes profdata and replaces train.* and build/PGO.
    # Require a caller's reviewed/preserved-history receipt before even staging.
    hp = Path(spec['history_review']['path']).resolve()
    need(sha(hp) == spec['history_review']['sha256'], 'Wrong historical-output review')
    history = read(hp)
    need(history['reviewed_by'] == '/root' and history['source_root'] == str(root)
         and history['status'] == 'HISTORICAL_OUTPUTS_REVIEWED_AND_PRESERVED'
         and history['no_live_writer_to_target_build_tree'] is True, 'ROOT preservation/live-writer review required')
    need(history['reviewed_paths'] == [str((root / 'build/pgo-work').resolve()), str((root / 'build/PGO').resolve())],
         'Review BOTH official mutable output trees')
    if history['preserved_pins']:
        mutable = [(root / p).resolve() for p in ('build/pgo-work', 'build/PGO')]
        need(all(not any(Path(p).resolve().is_relative_to(folder) for folder in mutable)
                 for p in history['preserved_pins']), 'Historical copies must survive outside overwritten output trees')
        check(history['preserved_pins'])
    else:
        need(not (root / 'build/pgo-work').exists() and not (root / 'build/PGO').exists(),
             'Existing output trees require preserved historical pins')
    need(all(spec[k] > 0 for k in ('rss_cap_gb', 'mem_budget_mb', 'min_available_gib')), 'Positive memory values required')
    # Preparation only creates its NEW external training apparatus and preview.
    dest.mkdir(parents=True)
    train = dest / 'training/Cantrips'; train.mkdir(parents=True)
    shutil.copy2(actual_cod, train / 'Cantrips.cod')
    original = read(common / 'Cantrips.profile.json')
    altered = json.loads(json.dumps(original))
    altered.setdefault('value_play', {}).update(mull_gen_depth=1, mull_gen_budget_ms=3)
    write(train / 'Cantrips.profile.json', altered)
    restored = json.loads(json.dumps(altered))
    for key in ('mull_gen_depth', 'mull_gen_budget_ms'):
        if key in original.get('value_play', {}):
            restored['value_play'][key] = original['value_play'][key]
        else:
            restored['value_play'].pop(key)
    if 'value_play' not in original:
        restored.pop('value_play')
    need(restored == original, 'Training copy changed more than the two GEN keys')
    argv = ['./build.sh', 'pgo', *['decks/' + name for name in EIGHT], str(train)]
    env = sanitized(); env.update(PGO_GAMES='48', PYTHONDONTWRITEBYTECODE='1')
    with (dest / 'preview.stdout').open('x') as out, (dest / 'preview.stderr').open('x') as err:
        rc = subprocess.run(['python3', 'scripts/pgo_train_manifest.py', str(dest / 'training-preview.json'),
                             *argv[2:]], cwd=root, env=env, stdout=out, stderr=err).returncode
    need(rc == 0, 'Official manifest preview failed; retain stage for diagnosis')
    jobs = read(dest / 'training-preview.json')['jobs']
    need(len(jobs) == 9 and sum(j['games'] for j in jobs) == 432, 'Wrong official training geometry')
    for job, name in zip(jobs, EIGHT + ['Cantrips']):
        need(job['name'] == 'gen_' + name and job['games'] == 48 and job['seed'] == 7001
             and job['ignore_play_profile'] is True and job['depth'] > 0 and job['budget_ms'] > 0,
             'Unexpected named training settings')
    need((jobs[-1]['depth'], jobs[-1]['budget_ms']) == (1, 3), 'Training Cantrips must be GENd1b3')
    need((root / jobs[-1]['deck']).resolve() == train / 'Cantrips.cod'
         and (root / jobs[-1]['profile']).resolve() == train / 'Cantrips.profile.json', 'Preview must use COPY')
    for job, name in zip(jobs[:8], EIGHT):
        need(job['deck'] == f'decks/{name}/{name}.cod' and job.get('profile') == f'decks/{name}/{name}.profile.json',
             'The eight original training apparatus paths must stay unchanged')
    inventories = {str(root / 'decks' / name): pins(files(root / 'decks' / name)) for name in EIGHT}
    inventories[str(root / 'decks/Cantrips')] = pins(files(root / 'decks/Cantrips'))
    inventories[str(common)] = pins(files(common))
    inventories[str(train)] = pins(files(train))
    pinned = dict(spec['input_pins'])
    tracked = [root / rel for rel in git(root, 'ls-files', 'src', 'test', 'scripts', 'cmake').splitlines()]
    tracked += [root / p for p in SCRIPT_PATHS + ['CMakeLists.txt', 'CMakePresets.json']]
    pinned.update(pins([p for p in tracked if p.is_file()]))
    pinned.update(pins([input_path.resolve(), qpath, hp, BASELINE / 'receipt.json', actual_cod,
                       common / 'Cantrips.profile.json', dest / 'training-preview.json']))
    pinned.update(history['preserved_pins'])
    for mapping in inventories.values():
        pinned.update(mapping)
    shutil.copy2(Path(__file__).resolve(), dest / 'driver.py')
    pinned[str(dest / 'driver.py')] = sha(dest / 'driver.py')
    st = dict(status='STAGED_NOT_STARTED', utc=utc(), source_root=str(root),
              source_tree=spec['source_tree'], test_tree=spec['test_tree'], source_commit=git(root, 'rev-parse', 'HEAD'),
              argv=argv, candidate_flags=flags, input_pins=pinned, apparatus_inventories=inventories,
              official_script_pins=spec['official_script_pins'], driver_sha256=sha(dest / 'driver.py'),
              memory={k: spec[k] for k in ('rss_cap_gb', 'mem_budget_mb', 'min_available_gib')},
              jemalloc_required=spec['jemalloc_required'], training_preview_sha256=sha(dest / 'training-preview.json'),
              functional_qualification_sha256=sha(qpath), scope=SCOPE)
    write(dest / 'pre-training-inputs.json', st)
    fresh(st)
    print(json.dumps({k: v for k, v in st.items() if k not in ('input_pins', 'apparatus_inventories')}, indent=2))


def process_identity(pid):
    path = Path('/proc') / str(pid)
    fields = (path / 'stat').read_text().rsplit(')', 1)[1].split()
    return dict(pid=pid, start_time_ticks=int(fields[19]), cmdline_sha256=sha(path / 'cmdline'))


def ticks(pid):
    rows = {}
    for path in (Path('/proc') / str(pid) / 'task').glob('*/stat'):
        try:
            fields = path.read_text().rsplit(')', 1)[1].split()
            rows[path.parent.name] = int(fields[11]) + int(fields[12])
        except FileNotFoundError:
            pass
    return rows


def run(dest, admission_path):
    st = read(dest / 'pre-training-inputs.json'); fresh(st)
    need(not (dest / 'STARTED.json').exists(), 'Never duplicate or resume this build')
    admission = read(admission_path)
    workers = int(subprocess.check_output(['nproc'], text=True).strip())
    need(admission['approved_by'] == '/root' and admission['admitted'] is True
         and admission['pre_training_sha256'] == sha(dest / 'pre-training-inputs.json')
         and admission['workers'] == workers, 'ROOT exact-stage/fresh-nproc admission required')
    for key in ('completion_waiter_evidence', 'separate_two_hour_timer_evidence', 'ownership_timer_evidence',
                'same_type_backup', 'box_load_audit', 'historical_output_review_reconfirmed'):
        need(bool(admission[key]), f'ROOT must independently verify {key}')
    # Keep ownership descriptors open through all official build phases.
    paths = [PRIMARY / 'build/cantrips-selected-source-pgo.lock']
    if admission['route'] == 'idle':
        paths += [PRIMARY / 'build/cantrips-next-big.lock', PRIMARY / 'build/cantrips-tail-next-big.lock']
    else:
        need(admission['route'] == 'measured_tail' and admission['tail_approval']['approved_by'] == '/root'
             and admission['tail_approval']['next_stage'] == 'official_selected_source_pgo_compile1_train_nproc',
             'No implicit lock bypass; explicit ROOT measured-tail approval required')
    locks = []
    for path in paths:
        handle = path.open('a'); fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB); locks.append(handle)
    mem = dict((k, int(v.split()[0])) for k, v in
               (line.split(':', 1) for line in Path('/proc/meminfo').read_text().splitlines()))
    need(mem['MemAvailable'] / 1024 ** 2 >= st['memory']['min_available_gib'], 'Available RAM below reviewed minimum')
    sampled = None
    if admission['route'] == 'measured_tail':
        expected = admission['tail_approval']['existing_processes']
        need(expected and len({p['pid'] for p in expected}) == len(expected), 'Identify all existing tail PIDs exactly')
        need(all(process_identity(p['pid']) == p for p in expected), 'Stale/reused tail PID')
        before = {p['pid']: ticks(p['pid']) for p in expected}; begin = time.monotonic(); time.sleep(2)
        elapsed = time.monotonic() - begin; hz = os.sysconf('SC_CLK_TCK')
        sampled = {str(p['pid']): sum(max(0, v - before[p['pid']].get(k, v))
                   for k, v in ticks(p['pid']).items()) / hz / elapsed for p in expected}
        need(all(process_identity(p['pid']) == p for p in expected), 'Tail identity changed during sample')
        need(sum(sampled.values()) <= workers / 2, 'Existing combined measured CPU exceeds half affinity')
    env = sanitized()
    env.update(PGO_GAMES='48', PGO_THREADS=str(workers), PGO_COMPILE_JOBS='1', MTG_BUILD_JOBS='1',
               MTG_RSS_CAP_GB=str(st['memory']['rss_cap_gb']), MTG_MEM_BUDGET_MB=str(st['memory']['mem_budget_mb']),
               MTG_HEURISTIC_DEFAULTS_FILE=str(Path(st['source_root']) / 'src/ai/data/heuristic_defaults.env'),
               PYTHONDONTWRITEBYTECODE='1')
    env.update({k: '1' if v else '0' for k, v in st['candidate_flags'].items()})
    fresh(st)
    write(dest / 'STARTED.json', dict(utc=utc(), pid=os.getpid(), workers=workers, compile_jobs=1,
          argv=st['argv'], pre_training_sha256=sha(dest / 'pre-training-inputs.json'),
          admission_sha256=sha(admission_path), admission=admission, memory_kib=mem,
          measured_existing_cpu_cores=sampled, env={k: v for k, v in env.items() if k.startswith(('MTG_', 'PGO_'))}, scope=SCOPE))
    # Existing established compiler/search stack allowance, recorded explicitly.
    soft, hard = resource.getrlimit(resource.RLIMIT_STACK)
    need(hard == resource.RLIM_INFINITY or hard >= 65536 * 1024, 'Host stack hard limit below 64MiB')
    resource.setrlimit(resource.RLIMIT_STACK, (65536 * 1024, hard))
    with (dest / 'build.stdout').open('x') as out, (dest / 'build.stderr').open('x') as err:
        child = subprocess.Popen(st['argv'], cwd=st['source_root'], env=env, stdout=out, stderr=err)
        write(dest / 'BUILD_PID.json', dict(pid=child.pid, parent_pid=os.getpid(), utc=utc(), stack_kib=65536))
        rc = child.wait()
    write(dest / 'BUILD_EXIT.json', dict(pid=child.pid, normal_exit=rc >= 0, exit_code=rc, utc=utc()))
    fresh(st)
    write(dest / 'RUNNER_COMPLETE.json', dict(exit_code=rc, utc=utc(),
          pre_training_sha256=sha(dest / 'pre-training-inputs.json'),
          pins=pins([dest / n for n in ('STARTED.json', 'BUILD_PID.json', 'BUILD_EXIT.json', 'build.stdout', 'build.stderr')])))
    raise SystemExit(rc if rc >= 0 else 1)


def qualify(dest, launcher_exit):
    st = read(dest / 'pre-training-inputs.json'); fresh(st); root = Path(st['source_root'])
    started, build, runner, actual = [read(p) for p in (dest / 'STARTED.json', dest / 'BUILD_EXIT.json',
                                                       dest / 'RUNNER_COMPLETE.json', launcher_exit)]
    need(build['normal_exit'] is True and build['exit_code'] == runner['exit_code'] == actual['exit_code'] == 0,
         'Actual official build, runner, and observed launcher normal0 required')
    stage_sha = sha(dest / 'pre-training-inputs.json')
    need(started['pre_training_sha256'] == runner['pre_training_sha256'] == actual['pre_training_sha256'] == stage_sha,
         'Normal exits belong to another input stage')
    check(runner['pins'])
    train = root / 'build/pgo-work'; output = root / 'build/PGO'
    need((output / 'SRC_TREE').read_text().strip() == (train / 'TRAIN_SRC_TREE').read_text().strip() == st['source_tree'],
         'Actual fresh source stamps differ')
    need((train / 'TRAIN_ARGS').read_bytes() == b''.join(x.encode() + b'\0' for x in st['argv'][2:]), 'Actual training argument bytes differ')
    need((output / 'TRAINED_ON').read_text().splitlines() == st['argv'][2:], 'Actual TRAINED_ON differs')
    need(sha(train / 'train.manifest.json') == st['training_preview_sha256'], 'Actual manifest differs from pinned official preview')
    jobs = read(train / 'train.manifest.json')['jobs']; log = (train / 'train.log').read_text(); err = (train / 'train.err').read_text()
    need(len(re.findall(r'^=== BATCH done \(9 jobs, 432 games\) ===$', log, re.M)) == 1, 'Actual complete432 training footer required')
    summaries = {}
    for name, n, avg, dg, ms, units, cpu in re.findall(r'^(.+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)(?: .*)?$', log, re.M):
        need(name not in summaries, 'Duplicate training summary')
        summaries[name] = dict(played=int(n), average=float(avg), digest=dg, ms=int(ms), units=int(units), cpu=int(cpu))
    need(set(summaries) == {j['name'] for j in jobs} and all(summaries[j['name']]['played'] == 48 for j in jobs), 'Incomplete training jobs')
    need(re.findall(r'^\[batch\] workers=(\d+) ', err, re.M) == [str(started['workers'])], 'Training did not use fresh nproc')
    for job in jobs:
        need(len(re.findall(r'^\[play\] ' + re.escape(job['name']) + rf" depth={job['depth']} budget={job['budget_ms']}ms ", err, re.M)) == 1,
             'Actual GEN settings differ from preview')
    cache = (train / 'CMakeCache.txt').read_text()
    need('CMAKE_BUILD_TYPE:STRING=Release' in cache and '-fprofile-use=' in cache and '-fprofile-partial-training' in cache
         and '-flto=1' in cache and f'CMAKE_HOME_DIRECTORY:INTERNAL={root}' in cache, 'Official optimized exact-source PGO/LTO configuration missing')
    need(re.search(r'^CMAKE_CXX_FLAGS_RELEASE:STRING=-O3 -DNDEBUG$', cache, re.M), 'Unexpected Release optimization flags')
    use_flags = re.search(r'^CMAKE_CXX_FLAGS:STRING=(.*)$', cache, re.M)
    need(use_flags and '-fprofile-use=' in use_flags[1] and '-fprofile-partial-training' in use_flags[1]
         and '-flto=1' in use_flags[1] and '-fprofile-generate' not in use_flags[1], 'Actual profile-use flags missing')
    libraries = {}
    for binary in ('mtg', 'mtg-analyze'):
        text = subprocess.check_output(['ldd', str(output / binary)], text=True, env=sanitized())
        need('not found' not in text, 'Unresolved runtime library')
        resolved = []
        for line in text.splitlines():
            match = re.search(r'=> (/\S+) \(', line) or re.match(r'\s*(/\S+) \(', line)
            if match:
                resolved.append(Path(match[1]).resolve())
        need(resolved, 'Expected Linux dynamic PGO library resolution')
        if st['jemalloc_required']:
            dyn = subprocess.check_output(['readelf', '-d', str(output / binary)], text=True)
            need(re.search(r'NEEDED.*libjemalloc', dyn) and any('jemalloc' in str(p) for p in resolved), 'Qualified jemalloc lost')
        libraries[binary] = dict(ldd=text, pins=pins(resolved))
    allpins = dict(st['input_pins'])
    for rel in ['build/PGO/mtg', 'build/PGO/mtg-analyze', 'build/PGO/SRC_TREE', 'build/PGO/TRAINED_ON',
                'build/pgo-work/TRAIN_SRC_TREE', 'build/pgo-work/TRAIN_ARGS', 'build/pgo-work/train.manifest.json',
                'build/pgo-work/train.log', 'build/pgo-work/train.err', 'build/pgo-work/CMakeCache.txt']:
        allpins[str(root / rel)] = sha(root / rel)
    allpins.update(pins([dest / 'pre-training-inputs.json', launcher_exit, dest / 'RUNNER_COMPLETE.json']))
    for library in libraries.values():
        allpins.update(library['pins'])
    check(allpins); fresh(st)
    # Relative source-root keys preserve the early-cost stager's actual contract;
    # external training/qualification/library pins remain absolute Path keys.
    relative = {str(Path(p).relative_to(root)) if Path(p).is_relative_to(root) else p: h for p, h in allpins.items()}
    result = dict(status='SELECTED_SOURCE_OFFICIAL_PGO_COMPLETE_NOT_POLICY_ADOPTED', utc=utc(), normal_rc=0,
                  source_tree=st['source_tree'], test_tree=st['test_tree'], pins=relative,
                  training_results=summaries, libraries=libraries, candidate_flags=st['candidate_flags'],
                  input_receipt_sha256=stage_sha, launcher_exit_sha256=sha(launcher_exit), scope=SCOPE,
                  overall_certificate=False)
    write(dest / 'qualified.json', result)
    print(json.dumps({k: v for k, v in result.items() if k != 'pins'}, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__); sub = parser.add_subparsers(dest='command', required=True)
    p = sub.add_parser('stage'); p.add_argument('input', type=Path); p.add_argument('stage', type=Path)
    p = sub.add_parser('run'); p.add_argument('stage', type=Path); p.add_argument('--admission', type=Path, required=True)
    p = sub.add_parser('qualify'); p.add_argument('stage', type=Path); p.add_argument('--launcher-exit', type=Path, required=True)
    a = parser.parse_args()
    if a.command == 'stage': stage(a.input.resolve(), a.stage)
    elif a.command == 'run': run(a.stage.resolve(), a.admission.resolve())
    else: qualify(a.stage.resolve(), a.launcher_exit.resolve())


if __name__ == '__main__':
    main()
