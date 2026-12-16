#!/usr/bin/env python3
"""Reconcile Gods job rows and the archived perf sample/cycle totals."""
import gzip
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
FULL = HERE.parent / 'full-candidate-combined-1536000-complete/batch.out'
meta = json.loads((HERE / 'meta.json').read_text())
result = json.loads((HERE / 'result.json').read_text())
assert all(meta['passes'][arm]['exit'] == 0 for arm in ('old', 'trial'))
job_pat = re.compile(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)')

def jobs(path):
    out = {}
    for line in path.open():
        m = job_pat.match(line)
        if m:
            out[m[1]] = {'played': int(m[2]), 'avg': float(m[3]), 'digest': m[4],
                         'units': int(m[6]), 'cpu': int(m[7])}
    return out

published = jobs(FULL)
for arm in ('old', 'trial'):
    run = (HERE / f'{arm}.out').read_text()
    assert '=== BATCH done (20 jobs, 200 games) ===' in run
    rows = jobs(HERE / f'{arm}.out')
    assert len(rows) == 20
    for name, row in rows.items():
        assert name in published
        assert all(row[x] == published[name][x] for x in ('played', 'avg', 'digest', 'units'))
    assert sum(x['played'] for x in rows.values()) == 200
    assert sum(x['cpu'] for x in rows.values()) == result['rows'][arm]['cpu_ms']
    assert sum(x['units'] for x in rows.values()) == result['rows'][arm]['units']
    n = cycles = 0
    with gzip.open(HERE / f'perf-{arm}-script.txt.gz', 'rt', errors='replace') as f:
        for line in f:
            m = re.search(r':\s+(\d+) cycles:Pu:', line)
            if m:
                n += 1
                cycles += int(m[1])
    assert cycles == result['perf'][arm]['event_cycles']
    assert n >= result['perf'][arm]['samples_k'] * 1000
    with gzip.open(HERE / f'perf-{arm}-report.txt.gz', 'rt', errors='replace') as f:
        report = f.read()
    assert f'# Event count (approx.): {cycles}' in report
    assert '# Total Lost Samples: 0' in report
assert abs(result['trial_old_cpu_ratio'] - result['rows']['trial']['cpu_ms'] /
           result['rows']['old']['cpu_ms']) < 1e-12
assert abs(result['trial_old_cycles_ratio'] - result['perf']['trial']['event_cycles'] /
           result['perf']['old']['event_cycles']) < 1e-12
print('OK: 40/40 published game-job rows and both archived perf sample/cycle totals')
