#!/usr/bin/env python3
"""Pack the slim-sidecar fresh 1543000 paired block, its d8 b0 recoveries and the changed-game sidecar-off ablation."""

import gzip
import hashlib
import json
import shutil
import tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
HERE = Path(__file__).resolve().parent
DEST = HERE / 'fresh1543000_slim_sidecar'
TREE = '5d68a43dfaac9d03e07a31eb0f6b735992ea86f1'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def pack(source, dest, names, glob, err='batch.err'):
    dest.mkdir(parents=True)
    for name in names:
        shutil.copy2(source / name, dest / name)
    with (source / err).open('rb') as stream, gzip.open(dest / 'batch.err.gz', 'wb') as zipped:
        shutil.copyfileobj(stream, zipped)
    files = sorted(p for p in (source / glob).iterdir() if p.suffix in ('.wins', '.units'))
    with tarfile.open(dest / 'wins.tar.gz', 'w:gz') as archive:
        for path in files:
            archive.add(path, arcname=f'{glob}/' + path.name, recursive=False)
    return {p.name: sha(p) for p in files}


def main():
    assert not DEST.exists(), DEST
    block = ROOT / 'slim-sidecar-fresh1543000'
    meta = json.loads((block / 'meta.json').read_text())
    result = json.loads((block / 'result.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and result['status'] == 'COMPLETE'
    assert meta['source_tree'] == result['source_tree'] == TREE
    assert sha(block / 'manifest.json') == meta['manifest_sha256']
    note = {'source_tree': TREE, 'binary_sha256': meta['binary_sha256']}
    note['block'] = pack(block, DEST / 'block', ['manifest.json', 'meta.json', 'result.json', 'all-games.json.gz',
                                                 'main69-table.md', 'batch.out'], 'wins')
    assert len(note['block']) == 27600
    recover = ROOT / 'slim-sidecar-fresh1543000-recover'
    rmeta = json.loads((recover / 'meta.json').read_text())
    assert rmeta['status'] == 'ENGINE_COMPLETE' and rmeta['source_tree'] == TREE
    note['recover'] = pack(recover, DEST / 'recover', ['manifest.json', 'meta.json', 'batch.out'], 'wins')
    ablation = ROOT / 'fresh1543000-changed-ablation'
    note['ablation'] = pack(ablation, DEST / 'changed_off_ablation', ['manifest.json', 'off.env', 'run.sh', 'off.out'], 'off', 'off.err')
    (DEST / 'archive_manifest.json').write_text(json.dumps(note, sort_keys=True, indent=1) + '\n')
    print(DEST, {k: len(v) for k, v in note.items() if isinstance(v, dict)})


if __name__ == '__main__':
    main()
