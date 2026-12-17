#!/usr/bin/env python3
"""Pack the complete fresh paired depth-one screen into the private archive."""

import gzip
import hashlib
import json
import shutil
import tarfile
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-heldout')
DEST = Path(__file__).resolve().parent / 'narrow-slotbound-followup-complete/heldout_depth1'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    assert not DEST.exists(), DEST
    meta = json.loads((SOURCE / 'meta.json').read_text())
    result = json.loads((SOURCE / 'result.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert result['status'] == 'COMPLETE'
    assert meta['source_tree'] == result['source_tree'] == TREE
    assert meta['binary_sha256'] == result['binary_sha256']
    assert sha(SOURCE / 'manifest.json') == meta['manifest_sha256'] == result['manifest_sha256']
    jobs = json.loads((SOURCE / 'manifest.json').read_text())['jobs']
    assert len(jobs) == meta['jobs'] == 13800
    assert sum(job['games'] for job in jobs) == meta['games'] == 138000
    assert len(result['job_checksums']) == 13800
    assert '=== BATCH done (13800 jobs, 138000 games) ===' in (SOURCE / 'batch.out').read_text()
    wins = sorted((SOURCE / 'wins').glob('*.wins'))
    units = sorted((SOURCE / 'wins').glob('*.units'))
    assert len(wins) == len(units) == 13800
    assert {p.stem for p in wins} == {p.stem for p in units} == {job['name'] for job in jobs}
    DEST.mkdir(parents=True)
    for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz',
                 'main69-table.md', 'batch.out'):
        shutil.copy2(SOURCE / name, DEST / name)
    with (SOURCE / 'batch.err').open('rb') as stream, gzip.open(DEST / 'batch.err.gz', 'wb') as zipped:
        shutil.copyfileobj(stream, zipped)
    with tarfile.open(DEST / 'wins.tar.gz', 'w:gz') as archive:
        for path in sorted(wins + units):
            archive.add(path, arcname='wins/' + path.name, recursive=False)
    note = {'source_dir': str(SOURCE), 'source_tree': TREE,
            'binary_sha256': meta['binary_sha256'], 'jobs': len(jobs),
            'games': sum(job['games'] for job in jobs),
            'wins_files': len(wins), 'units_files': len(units),
            'archive_script_sha256': sha(Path(__file__))}
    (DEST / 'archive_manifest.json').write_text(json.dumps(note, sort_keys=True) + '\n')
    print('archived', len(jobs), 'jobs and', len(wins) + len(units), 'raw files in', DEST)


if __name__ == '__main__':
    main()
