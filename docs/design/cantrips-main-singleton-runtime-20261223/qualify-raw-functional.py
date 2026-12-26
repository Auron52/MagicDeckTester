#!/usr/bin/env python3
"""Preserve source-bound raw functional evidence; negative tests never become validation."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def require(value, message):
    if not value:
        raise ValueError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage', type=Path)
    args = parser.parse_args()
    stage = args.stage.resolve()
    st = read(stage / 'STAGED.json')
    root = Path(st['root'])
    host = read(stage / 'launcher-exit.json')
    timer = read(stage / 'ROOT_2H_EXIT.json')
    parent = read(stage / 'ROOT_PARENT_COMPLETE.json')
    require(host['exit_code'] in (0, 1) and timer['exit_code'] == 0,
            'Need actual normal host return and retired timer')
    require(host['stage_sha256'] == timer['stage_sha256'] == sha(stage / 'STAGED.json'),
            'Actual return belongs to another stage')
    require(parent['exit_code'] == host['exit_code'], 'Parent/host exit differs')
    require(subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=root,
                                    text=True).strip() == st['source'], 'Source moved')
    require(subprocess.check_output(['git', 'rev-parse', 'HEAD:test'], cwd=root,
                                    text=True).strip() == st['tests'], 'Tests moved')
    subprocess.run(['git', 'diff', '--quiet', 'HEAD', '--', 'src', 'test'], cwd=root, check=True)
    for rel, expected in st['pins'].items():
        require(sha(root / rel) == expected, 'Changed frozen input ' + rel)
    rows, executed = [], parent['rows']
    require(executed and executed[0]['name'] == 'build', 'Missing official build')
    build_ok = executed[0]['exit_code'] == 0
    require(len(executed) == (len(st['commands']) if build_ok else 1), 'Incomplete collection')
    for command, row in zip(st['commands'], executed):
        name = command['name']
        require(row['name'] == name, 'Reordered collection')
        started = read(stage / (name + '.STARTED.json'))
        actual = read(stage / (name + '.EXIT.json'))
        require(actual == row and started['pid'] == row['pid'], 'Wrong process receipt ' + name)
        require(started['argv'] == command['argv'] and started['cwd'] == str(root),
                'Wrong command ' + name)
        require(all(started['env'].get(k) == v for k, v in command['env'].items()),
                'Wrong arm ' + name)
        for stream in ('stdout', 'stderr'):
            require(sha(stage / (name + '.' + stream)) == row[stream + '_sha256'],
                    'Changed output ' + name)
        text = (stage / (name + '.stdout')).read_text() + (stage / (name + '.stderr')).read_text()
        counts = {}
        if name != 'build':
            for label in ('test cases', 'assertions'):
                match = re.search(r'\[doctest\] ' + label +
                                  r':\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed', text)
                if match:
                    counts[label] = dict(zip(('total', 'passed', 'failed'), map(int, match.groups())))
            require(len(counts) == 2 and all(v['total'] > 0 for v in counts.values()),
                    'Missing positive case/assertion counts ' + name)
            if 'expected_case_count' in command:
                require(counts['test cases']['total'] == command['expected_case_count'],
                        'Unexpected executed case count ' + name)
            if row['exit_code'] == 0:
                require(all(v['failed'] == 0 and v['passed'] == v['total'] for v in counts.values()),
                        'Exit0 with failing/missing assertions ' + name)
        rows.append(dict(row, argv=command['argv'], env=command['env'], counts=counts))
    require(host['exit_code'] == int(not build_ok or any(row['exit_code'] != 0 for row in rows)),
            'Raw collection exit inconsistent with child results')
    binaries = {}
    if build_ok:
        dest = stage / 'completed-binaries'
        dest.mkdir(exist_ok=False)
        for target in st['commands'][0]['argv'][st['commands'][0]['argv'].index('--target') + 1:]:
            source = root / 'build/Release' / target
            expected = sha(source)
            shutil.copy2(source, dest / target)
            require(sha(dest / target) == expected, 'Binary changed while snapshotting ' + target)
            binaries[target] = expected
    report = dict(status='RAW_COLLECTION_ONLY_NEGATIVES_RETAINED',
                  utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  source=st['source'], tests=st['tests'], stage_sha256=sha(stage / 'STAGED.json'),
                  qualifier_sha256=sha(__file__), build_succeeded=build_ok,
                  actual_host_exit=host, actual_timer_exit=timer, rows=rows,
                  negative_commands=[r['name'] for r in rows if r['exit_code'] != 0],
                  completed_binary_sha256=binaries,
                  scope='Receipt and positive-count collection only. Every nonzero is retained. '
                        'No equivalence, functional adoption, quality, timing or deck certificate. '
                        'ROOT must diagnose negatives and inspect strict oracle/assertion details.')
    (stage / 'RAW_COLLECTION.json').open('x').write(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: report[k] for k in ('status', 'source', 'tests', 'build_succeeded',
                                           'negative_commands', 'completed_binary_sha256')}, indent=2))


if __name__ == '__main__':
    main()
