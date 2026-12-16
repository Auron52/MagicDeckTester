#!/usr/bin/env python3
"""Archive the verified fresh alpha/Bloom population without changing source."""

import gzip
import json
import shutil
import subprocess
import tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/full-alpha-bloom-1541000')
DEST = ROOT / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete'
CHECK = ROOT / 'logs/mana-proto-a/bpcomp1057-depth-guard/check-full-alpha-bloom-1541000.py'


def main():
    meta = json.loads((SOURCE / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    subprocess.check_call(['python3', str(CHECK)], cwd=ROOT)
    result = json.loads((SOURCE / 'result.json').read_text())
    assert result['status'] == 'COMPLETE' and len(result['job_checksums']) == 13800
    DEST.mkdir(exist_ok=True)
    for name in ('manifest.json', 'meta.json', 'result.json', 'all-games.json.gz',
                 'main69-table.md', 'batch.out'):
        shutil.copyfile(SOURCE / name, DEST / name)
    with gzip.open(DEST / 'batch.err.gz', 'wb', compresslevel=6) as stream:
        with (SOURCE / 'batch.err').open('rb') as raw:
            shutil.copyfileobj(raw, stream)
    files = sorted((SOURCE / 'wins').glob('*.wins')) + sorted((SOURCE / 'wins').glob('*.units'))
    assert len(files) == 27600
    with tarfile.open(DEST / 'wins.tar.gz', 'w:gz') as archive:
        for path in files:
            archive.add(path, arcname=f'wins/{path.name}', recursive=False)
    print('archived', len(files), 'raw game-log files in', DEST)


if __name__ == '__main__':
    main()
