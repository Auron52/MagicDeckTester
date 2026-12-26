#!/usr/bin/env python3
"""Supervised exact-target native replay; execution requires separate ROOT GO."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import subprocess
import time


def sha(path):
    digest = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    with Path(path).open('x') as output:
        output.write(json.dumps(value, indent=2, sort_keys=True) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(stage, st):
    for relative, expected in st['pins'].items():
        path = stage / relative
        require(path.is_file() and not path.is_symlink() and sha(path) == expected,
                'Diagnostic input pin mismatch: ' + relative)
    for directory in ('bin', 'src', 'lib', 'decks'):
        actual = set()
        for path in (stage / directory).rglob('*'):
            require(not path.is_symlink(), 'Unexpected runtime input symlink')
            if path.is_file():
                actual.add(str(path.relative_to(stage)))
        expected = {name for name in st['pins'] if name.startswith(directory + '/')}
        require(actual == expected, 'Runtime input inventory changed: ' + directory)
    cost = Path(st['cost_stage'])
    require(sha(cost / 'comparison.json') == st['cost_comparison_sha256'],
            'Qualified original comparison changed')
    require(sha(stage / 'bin/mtg') == st['binary_sha256'], 'Wrong diagnostic binary')
    require(sha(st['complete_mismatch_report']) == st['complete_mismatch_report_sha256'],
            'Complete mismatch report changed')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('admission', type=Path)
    args = parser.parse_args()
    stage = args.stage.resolve()
    admission_path = args.admission.resolve()
    st = read(stage / 'STAGED.json')
    require(st['status'] == 'NATIVE_WORK_REPLAY_PREPARED_NOT_RUN',
            'Require qualified diagnostic preparation')
    verify(stage, st)
    require(os.environ.get('MTG_LANE_SLOTS') == '2', 'Use box_lane --slots 2')
    require(os.environ.get('MTG_RSS_CAP_GB') == '6', 'Use box_lane --cap-gb 3')
    stage_sha = sha(stage / 'STAGED.json')
    write(stage / 'ROOT_PARENT.json', dict(
        status='DIAGNOSTIC_PARENT_AWAITING_MONITORED_GO', utc=utc(),
        pid=os.getpid(), lane_wrapper_pid=os.getppid(),
        stage_sha256=stage_sha, runner_sha256=sha(__file__),
        scope='Two physical games, two small-lane slots. No engine or sampler yet.'))
    while not (stage / 'ROOT_GO.json').exists():
        time.sleep(1)
    go = read(stage / 'ROOT_GO.json')
    adm = read(admission_path)
    require(go['owner'] == '/root' and go['parent_pid'] == os.getpid(), 'Wrong ROOT GO')
    require(go['stage_sha256'] == stage_sha
            and go['admission_sha256'] == sha(admission_path), 'GO pin mismatch')
    require(adm['admitted'] is True and adm['owner'] == '/root'
            and adm['stage_sha256'] == stage_sha and adm['workers'] == 2,
            'Fresh ROOT diagnostic admission required')
    require(adm['runner_sha256'] == sha(__file__), 'Unreviewed diagnostic host')
    require(resource.getrlimit(resource.RLIMIT_STACK) == (67108864, 67108864),
            'Preserve 64 MiB soft/hard stack')
    require(len(os.sched_getaffinity(0)) == st['affinity_cpus'] == 32,
            'Preserve original affinity32 and derived default cache caps')
    actual_nproc = int(subprocess.check_output(['nproc'], text=True))
    require(adm['actual_nproc'] == actual_nproc and actual_nproc >= 2,
            'CPU-affinity admission changed')
    for key in ('completion_waiter_evidence', 'separate_two_hour_timer_evidence',
                'ownership_timer_evidence', 'same_type_backup', 'box_load_evidence'):
        require(bool(adm[key]), 'Missing admission evidence: ' + key)
    mem = dict((key, int(value.split()[0])) for key, value in
               (line.split(':', 1) for line in Path('/proc/meminfo').read_text().splitlines()))
    require(mem['MemAvailable'] / 1024 ** 2 >= 14, 'Need 14 GiB available')
    verify(stage, st)
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(('MTG_', 'DOCTEST_', 'PGO_', 'LD_', 'MALLOC_', 'GLIBC_TUNABLES'))}
    env.update(MTG_HEURISTIC_DEFAULTS_FILE=str(stage / 'src/ai/data/heuristic_defaults.env'),
               MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1', MTG_ESC_SKIP_LOG='1',
               MTG_RSS_CAP_GB='6', MTG_MEM_BUDGET_MB='8192')
    loader = stage / 'lib/ld-linux-x86-64.so.2'
    require(loader.is_file(), 'Expected pinned Linux runtime loader')
    prefix = [str(loader), '--inhibit-cache', '--library-path', str(stage / 'lib')]
    loader_argv = prefix + ['--list', str(stage / 'bin/mtg')]
    loader_started = utc()
    closure = subprocess.Popen(loader_argv, env=env, cwd=stage,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    loader_stdout, loader_stderr = closure.communicate()
    resolved = []
    for line in loader_stdout.splitlines():
        if 'linux-vdso' in line:
            continue
        match = re.search(r'=> (/\S+) \(', line) or re.match(r'\s*(/\S+) \(', line)
        require(match is not None, 'Unparsed loader resolution: ' + line)
        path = Path(match[1]).resolve()
        require(path.parent == (stage / 'lib').resolve()
                and st['pins'].get(str(path.relative_to(stage))) == sha(path),
                'Runtime dependency outside staged pinned closure: ' + str(path))
        resolved.append(str(path))
    write(stage / 'LOADER_CHECK.json', dict(utc=utc(), started_utc=loader_started,
          pid=closure.pid, parent_pid=os.getpid(), argv=loader_argv,
          exit_code=closure.returncode, stdout=loader_stdout, stderr=loader_stderr,
          resolved=resolved))
    expected_libraries = {str((stage / name).resolve())
                          for name in st['pins'] if name.startswith('lib/')}
    require(closure.returncode == 0 and not loader_stderr.strip()
            and len(resolved) == len(set(resolved)) and set(resolved) == expected_libraries,
            'Staged runtime loader closure mismatch')
    argv = prefix + [str(stage / 'bin/mtg'), '--batch', 'manifest.json',
                     '--threads', '2', '--gate-probe', '--game-log-dir', 'wins']
    write(stage / 'ADMISSION.json', adm)
    write(stage / 'STARTED.json', dict(utc=utc(), pid=os.getpid(), argv=argv,
          stage_sha256=stage_sha, admission_sha256=sha(admission_path),
          env={key: value for key, value in env.items() if key.startswith('MTG_')},
          memory_kib=mem, actual_nproc=actual_nproc,
          workers=2, worker_reason='Two exact native-work targets for fresh-process A/A and A/B; affinity retained for unchanged cache caps'))
    (stage / 'wins').mkdir()
    begin = time.monotonic()
    with (stage / 'batch.stdout').open('x') as stdout, (stage / 'batch.stderr').open('x') as stderr:
        child = subprocess.Popen(argv, cwd=stage, env=env, stdout=stdout, stderr=stderr)
        write(stage / 'ENGINE_STARTED.json', dict(pid=child.pid, parent_pid=os.getpid(),
              utc=utc(), argv=argv, stage_sha256=stage_sha))
        rc = child.wait()
    write(stage / 'ENGINE_EXIT.json', dict(pid=child.pid, utc=utc(), exit_code=rc,
          normal_exit=rc >= 0, wall_seconds=time.monotonic() - begin,
          stage_sha256=stage_sha))
    verify(stage, st)
    require(adm['runner_sha256'] == sha(__file__), 'Diagnostic host changed during run')
    write(stage / 'ROOT_PARENT_COMPLETE.json', dict(pid=os.getpid(), utc=utc(),
          exit_code=rc, stage_sha256=stage_sha))
    raise SystemExit(rc if rc >= 0 else 1)


if __name__ == '__main__':
    main()
