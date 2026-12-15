"""Preserve 34 inactive Oct24 log copies on BUILD; retain their original path.

No reference, active journal, tracked file, or worktree is eligible. Every byte
is hashed before copy, after copy, and through the replacement symlink before
the old storage is released. A failure leaves the available copies intact.
"""
import datetime
import hashlib
import json
import os
import shutil
import subprocess
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
SOURCE = ROOT / 'logs/deck-rename-leftovers/LandfallElementals'
OUT = ROOT / 'build/scratch/preserved-host-logs-20261215-landfall'
DEST = OUT / 'LandfallElementals'
OLD = SOURCE.with_name('LandfallElementals.preservation-20261215-original')

def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()

def inventory(path):
    rows = {}
    for p in sorted(path.iterdir()):
        assert p.is_file() and not p.is_symlink(), str(p)
        assert p.name.startswith('LandfallElementals.keepmodel.exhaustive.'), p.name
        assert not p.name.endswith('.journal'), 'An active journal is never eligible'
        assert p.stat().st_mtime < 1793491200, 'Only pre-November files are eligible'
        with p.open('rb') as f:
            digest = hashlib.file_digest(f, 'sha256').hexdigest()
        rows[p.name] = {'bytes': p.stat().st_size, 'sha256': digest}
    return rows

def assert_no_open_source():
    for pd in Path('/proc').iterdir():
        if not pd.name.isdigit():
            continue
        try:
            fds = list((pd / 'fd').iterdir())
        except OSError:
            continue
        for fd in fds:
            try:
                target = os.readlink(fd)
            except OSError:
                continue
            assert not (target == str(SOURCE) or target.startswith(str(SOURCE) + '/')), (pd.name, target)

assert SOURCE.is_dir() and not SOURCE.is_symlink() and not OLD.exists()
assert not subprocess.check_output(['git', 'ls-files', '--', str(SOURCE)], cwd=ROOT, text=True).strip()
assert_no_open_source()
OUT.mkdir(exist_ok=False)
receipt = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'source': str(SOURCE),
           'destination': str(DEST), 'stage': 'HASHING_ORIGINAL',
           'scope': 'Inactive Oct23/24 renamed-deck log copies only; no references/active journal'}

def save(stage):
    receipt['stage'] = stage
    receipt['observed'] = now()
    (OUT / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(json.dumps(receipt), flush=True)

save('HASHING_ORIGINAL')
before = inventory(SOURCE)
assert len(before) == 34 and sum(r['bytes'] for r in before.values()) == 1713908694
(OUT / 'inventory-before.json').write_text(json.dumps(before, indent=2) + '\n')
save('COPYING_PRESERVED_BYTES')
shutil.copytree(SOURCE, DEST, copy_function=shutil.copy2)
assert inventory(DEST) == before
assert inventory(SOURCE) == before
assert_no_open_source()
save('COPIES_VERIFIED_REPLACING_PATH')
SOURCE.rename(OLD)
SOURCE.symlink_to(DEST, target_is_directory=True)
assert inventory(SOURCE) == before
assert inventory(OLD) == before
save('ORIGINAL_PATH_VERIFIED_RELEASING_OLD_STORAGE')
assert {p.name for p in OLD.iterdir()} == set(before)
for name in before:
    (OLD / name).unlink()
OLD.rmdir()
assert SOURCE.is_symlink() and SOURCE.resolve() == DEST.resolve()
assert inventory(SOURCE) == before
receipt.update(file_count=len(before), preserved_bytes=sum(r['bytes'] for r in before.values()),
               host_free_bytes=shutil.disk_usage(ROOT).free, finished=now(),
               returncode=0, original_path_all_bytes_verified=True)
save('COMPLETE_VERIFIED_PRESERVATION')
