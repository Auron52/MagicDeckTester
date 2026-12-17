#!/usr/bin/env python3
"""Verify the slim sidecar published arm is byte-identical, game for game, to the verified pure arm."""

import json
import tarfile
import hashlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
SLIM = HERE / 'published_slim_sidecar_sidecar'
PURE = HERE / 'published_pure_sidecar_sidecar'


def main():
    slim = json.loads((SLIM / 'archive_manifest.json').read_text())
    pure = json.loads((PURE / 'archive_manifest.json').read_text())
    assert slim['source_tree'] == '5d68a43dfaac9d03e07a31eb0f6b735992ea86f1'
    assert slim['jobs'] == pure['jobs'] == 6900 and slim['games'] == pure['games'] == 69000
    assert slim['raw_wins_sha256'] == pure['raw_wins_sha256']
    assert slim['raw_units_sha256'] == pure['raw_units_sha256']
    with tarfile.open(SLIM / 'wins.tar.gz') as tar:
        seen = 0
        for member in tar:
            data = tar.extractfile(member).read()
            name = member.name.removeprefix('wins/')
            table = slim['raw_wins_sha256'] if name.endswith('.wins') else slim['raw_units_sha256']
            assert hashlib.sha256(data).hexdigest() == table[name], name
            seen += 1
    assert seen == 13800
    a = json.loads((SLIM / 'result.json').read_text())
    b = json.loads((PURE / 'result.json').read_text())
    for key in ('classification', 'outcome_changed_vs_prior_a', 'fd_only_trial'):
        if key in b:
            assert a[key] == b[key], key
    print('OK slim == pure: 6900 jobs, 13800 files byte-identical;',
          'cpu_ms slim', a['a_cost_totals']['cpu_ms'], 'pure', b['a_cost_totals']['cpu_ms'],
          'units', a['a_cost_totals']['units'], b['a_cost_totals']['units'])


if __name__ == '__main__':
    main()
