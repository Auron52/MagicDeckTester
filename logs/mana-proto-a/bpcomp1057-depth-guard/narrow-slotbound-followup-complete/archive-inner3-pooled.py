#!/usr/bin/env python3
"""Archive the inner-node pass (inner3, de29bf40c)'s pooled four-cohort screen (trial arms only)."""

import gzip
import hashlib
import json
import shutil
import tarfile
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner3-p100-pooled')
DEST = Path(__file__).resolve().parent / 'inner3_p100_pooled'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


meta = json.loads((SOURCE / 'meta.json').read_text())
assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
assert sha(SOURCE / 'manifest.json') == meta['manifest_sha256']
assert not DEST.exists()
wins = sorted((SOURCE / 'wins').iterdir())
assert len(wins) == 55200
DEST.mkdir()
for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz', 'pooled-table.md', 'batch.out'):
    shutil.copy2(SOURCE / name, DEST / name)
with (SOURCE / 'batch.err').open('rb') as s, gzip.open(DEST / 'batch.err.gz', 'wb') as z:
    shutil.copyfileobj(s, z)
with tarfile.open(DEST / 'wins.tar.gz', 'w:gz') as t:
    for p in wins:
        t.add(p, arcname='wins/' + p.name, recursive=False)
(DEST / 'archive_manifest.json').write_text(json.dumps({'source_dir': str(SOURCE), 'source_tree': meta['source_tree'],
    'binary_sha256': meta['binary_sha256'], 'files': len(wins),
    'raw_sha256': {p.name: sha(p) for p in wins}}, sort_keys=True) + '\n')
print(DEST, len(wins))
