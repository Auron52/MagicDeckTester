#!/usr/bin/env python3
"""Archive an extra paired held-out block (argv[1]) run on the m2 allowance build (both arms)."""

import gzip
import hashlib
import json
import shutil
import sys
import tarfile
from pathlib import Path

FIRST = int(sys.argv[1])
SOURCE = Path(f'/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance-p50-block{FIRST}')
DEST = Path(__file__).resolve().parent / f'block{FIRST}_allowance_p50'
TREE = 'b722b88fbcece24d3a56ba2c78bae40941075f0b'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


meta = json.loads((SOURCE / 'meta.json').read_text())
result = json.loads((SOURCE / 'result.json').read_text())
assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0 and result['status'] == 'COMPLETE'
assert meta['source_tree'] == result['source_tree'] == TREE and sha(SOURCE / 'manifest.json') == meta['manifest_sha256']
assert not DEST.exists()
wins = sorted((SOURCE / 'wins').iterdir())
assert len(wins) == 27600
DEST.mkdir()
for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz', 'main69-table.md', 'batch.out'):
    shutil.copy2(SOURCE / name, DEST / name)
with (SOURCE / 'batch.err').open('rb') as s, gzip.open(DEST / 'batch.err.gz', 'wb') as z:
    shutil.copyfileobj(s, z)
with tarfile.open(DEST / 'wins.tar.gz', 'w:gz') as t:
    for p in wins:
        t.add(p, arcname='wins/' + p.name, recursive=False)
(DEST / 'archive_manifest.json').write_text(json.dumps({'source_dir': str(SOURCE), 'source_tree': TREE,
    'binary_sha256': meta['binary_sha256'], 'files': len(wins),
    'raw_sha256': {p.name: sha(p) for p in wins}}, sort_keys=True) + '\n')
print(DEST, len(wins))
