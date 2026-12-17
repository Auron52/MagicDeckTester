#!/usr/bin/env python3
"""Make an exact audit manifest for every moved .wins or deterministic duel row."""

import hashlib
import json
import re
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
O = ROOT / 'build/scratch/duel/s1_attach_target_validation'
M = O / 'manifest300_k8.json'
OUT = O / 'changed_trace'
assert hashlib.sha256(M.read_bytes()).hexdigest() == \
    '133e4e4ad5535c6fc3a27c02d8683165ed05396ba8407609366080b23c324906'
assert (O / 'ALL.DONE').read_text().strip() == 'rc=0'
assert (O / 'report.DONE').read_text().strip() == 'rc=0'
manifest = json.loads(M.read_text())
jobs = manifest['jobs']
names = {job['name'] for job in jobs}
assert len(jobs) == len(names) == 300
report = (O / 'report.txt').read_text()
header = re.search(r'^COMPLETE: 300/300 K8 duels per arm; changed wins=(\d+), '
                   r'changed deterministic rows=(\d+)$', report, re.MULTILINE)
assert header is not None, 'missing strict audit header'
changed = {}
for match in re.finditer(r'^([^:\n]+): wins=(True|False) row=(True|False) ', report, re.MULTILINE):
    name, wins, row = match.groups()
    assert name in names and name not in changed, name
    assert wins == 'True' or row == 'True', name
    changed[name] = (wins == 'True', row == 'True')
assert sum(wins for wins, _ in changed.values()) == int(header.group(1))
assert sum(row for _, row in changed.values()) == int(header.group(2))
manifest['jobs'] = [job for job in jobs if job['name'] in changed]
assert len(manifest['jobs']) == len(changed)
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
(OUT / 'names.txt').write_text(''.join(name + '\n' for name in sorted(changed)))
print(f'PASS: selected {len(changed)} changed games; wins={header.group(1)}, rows={header.group(2)}')
