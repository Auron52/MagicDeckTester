#!/usr/bin/env python3
"""Pack a complete immutable 69-deck screen into the private evidence archive."""

import gzip
import hashlib
import json
import shutil
import sys
import tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
HERE = Path(__file__).resolve().parent / 'narrow-slotbound-followup-complete'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'
GROUPS = {
    'depth2': ('narrow-slotbound-published', 'published_depth2'),
    'depth1': ('narrow-slotbound-depth1-published', 'published_depth1'),
}


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main(label):
    source_name, dest_name = GROUPS[label]
    source = ROOT / source_name
    dest = HERE / dest_name
    assert not dest.exists(), dest
    meta = json.loads((source / 'meta.json').read_text())
    result = json.loads((source / 'result.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert result['status'] == 'COMPLETE'
    assert meta['source_tree'] == result['source_tree'] == TREE
    assert meta['binary_sha256'] == result['binary_sha256']
    assert sha(source / 'manifest.json') == meta['manifest_sha256'] == result['manifest_sha256']
    jobs = json.loads((source / 'manifest.json').read_text())['jobs']
    assert len(jobs) == 6900 and sum(job['games'] for job in jobs) == 69000
    assert '=== BATCH done (6900 jobs, 69000 games) ===' in (source / 'batch.out').read_text()
    wins = sorted((source / 'wins').glob('*.wins'))
    units = sorted((source / 'wins').glob('*.units'))
    assert len(wins) == len(units) == 6900
    assert {p.stem for p in wins} == {p.stem for p in units} == {j['name'] for j in jobs}
    dest.mkdir(parents=True)
    for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz',
                 'main69-table.md', 'batch.out'):
        shutil.copy2(source / name, dest / name)
    with (source / 'batch.err').open('rb') as stream, gzip.open(dest / 'batch.err.gz', 'wb') as zipped:
        shutil.copyfileobj(stream, zipped)
    with tarfile.open(dest / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted(wins + units):
            archive.add(path, arcname='wins/' + path.name, recursive=False)
    note = {'source_dir': str(source), 'source_tree': TREE,
            'binary_sha256': meta['binary_sha256'], 'jobs': len(jobs),
            'games': sum(job['games'] for job in jobs),
            'wins_files': len(wins), 'units_files': len(units),
            'raw_wins_sha256': {path.name: sha(path) for path in wins},
            'raw_units_sha256': {path.name: sha(path) for path in units}}
    (dest / 'archive_manifest.json').write_text(json.dumps(note, sort_keys=True) + '\n')
    print(label, dest, 'jobs', len(jobs), 'wins', len(wins), flush=True)


if __name__ == '__main__':
    assert len(sys.argv) == 2 and sys.argv[1] in GROUPS
    main(sys.argv[1])
