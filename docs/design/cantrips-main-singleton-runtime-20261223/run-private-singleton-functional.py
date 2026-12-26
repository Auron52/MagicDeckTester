#!/usr/bin/env python3
"""Collect PRIVATE singleton candidate/oracle raw correctness checks after rejected copy candidate."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import resource
import subprocess
import time


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    with Path(path).open('x') as stream:
        stream.write(json.dumps(value, indent=2) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    parser.add_argument('admission', type=Path)
    args = parser.parse_args()
    stage = args.stage.resolve()
    admission_path = args.admission.resolve()
    st = read(stage / 'STAGED.json')
    root = Path(st['root'])

    def verify():
        assert st['source'] == subprocess.check_output(
            ['git', 'rev-parse', 'HEAD:src'], cwd=root, text=True).strip()
        assert st['tests'] == subprocess.check_output(
            ['git', 'rev-parse', 'HEAD:test'], cwd=root, text=True).strip()
        subprocess.run(['git', 'diff', '--quiet', 'HEAD', '--', 'src', 'test'],
                       cwd=root, check=True)
        assert not subprocess.check_output(
            ['git', 'ls-files', '--others', '--exclude-standard', '--', 'src', 'test'],
            cwd=root, text=True).strip()
        for path, expected in st['pins'].items():
            assert sha(root / path) == expected, path
        assert sha(__file__) == st['runner_sha256']
        for path, expected in st['prerequisite_pins'].items():
            assert sha(path) == expected, path
        assert read(st['cost_strict_actual_exit'])['exit_code'] == 0
        assert read(st['native_compare_actual_exit'])['exit_code'] in (0, 1)

    verify()
    assert os.environ.get('MTG_LANE_SLOTS') == '2'
    assert resource.getrlimit(resource.RLIMIT_STACK) == (67108864, 67108864)
    write(stage / 'ROOT_PARENT.json', {
        'pid': os.getpid(), 'launcher_pid': os.getppid(), 'utc': utc(),
        'stage_sha256': sha(stage / 'STAGED.json'),
        'status': 'AWAITING_MONITORED_ROOT_GO_NO_BUILD_OR_TEST_STARTED'})
    while not (stage / 'ROOT_GO.json').exists():
        time.sleep(1)
    go = read(stage / 'ROOT_GO.json')
    adm = read(admission_path)
    assert go['owner'] == adm['owner'] == '/root'
    assert go['parent_pid'] == os.getpid()
    assert go['stage_sha256'] == adm['stage_sha256'] == sha(stage / 'STAGED.json')
    assert go['admission_sha256'] == sha(admission_path)
    assert adm['admitted'] is True and adm['workers'] == 2
    assert adm['runner_sha256'] == sha(__file__)
    assert adm['actual_nproc'] == int(subprocess.check_output(['nproc'], text=True))
    for field in ('completion_waiter_evidence', 'separate_two_hour_timer_evidence',
                  'ownership_timer_evidence', 'same_type_backup', 'box_load_evidence'):
        assert adm[field], field
    verify()
    write(stage / 'ADMISSION.json', adm)
    base = {key: value for key, value in os.environ.items()
            if not key.startswith(('MTG_', 'DOCTEST_', 'PGO_', 'LD_', 'MALLOC_', 'GLIBC_TUNABLES'))}
    base.update(MTG_BUILD_JOBS='2', MTG_BUILD_STAGED='1',
                MTG_HEURISTIC_DEFAULTS_FILE=str(root / 'src/ai/data/heuristic_defaults.env'),
                MTG_RSS_CAP_GB=os.environ['MTG_RSS_CAP_GB'])
    rows = []
    for command in st['commands']:
        env = dict(base, **command['env'])
        name = command['name']
        started = utc()
        with (stage / (name + '.stdout')).open('x') as out, (stage / (name + '.stderr')).open('x') as err:
            child = subprocess.Popen(command['argv'], cwd=root, env=env, stdout=out, stderr=err)
            write(stage / (name + '.STARTED.json'), {
                'pid': child.pid, 'parent_pid': os.getpid(), 'utc': started,
                'argv': command['argv'], 'cwd': str(root),
                'env': {k: v for k, v in env.items() if k.startswith('MTG_')}})
            code = child.wait()
        row = dict(name=name, pid=child.pid, started_utc=started, completed_utc=utc(),
                   exit_code=code, normal_exit=code >= 0,
                   stdout_sha256=sha(stage / (name + '.stdout')),
                   stderr_sha256=sha(stage / (name + '.stderr')))
        write(stage / (name + '.EXIT.json'), row)
        rows.append(row)
        verify()
        if name == 'build' and code != 0:
            break
    code = int(len(rows) != len(st['commands']) or any(r['exit_code'] != 0 for r in rows))
    write(stage / 'ROOT_PARENT_COMPLETE.json', {
        'pid': os.getpid(), 'utc': utc(), 'exit_code': code, 'rows': rows,
        'status': 'RAW_COLLECTION_ONLY_NOT_FINAL_VALIDATION',
        'warning': 'New singleton/oracle controls may fail. Retain every actual failure; no classification, equivalence or quality certificate is inferred.'})
    raise SystemExit(code)


if __name__ == '__main__':
    main()
