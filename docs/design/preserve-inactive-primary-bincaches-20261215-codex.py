"""Losslessly archive only inactive, reproducible binary caches on the HOST.

Profiles, raw generation data, journals and references are never candidates.
Emergency space recovery permits HOST disk below the engine's 4GiB floor;
stop before 64MiB remains and never unlink an unverified original.
"""
import atexit
import datetime
import gzip
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

P = Path('/workspaces/MagicDeckTester')
INPUT = P / 'build/scratch/root-cache-preservation-20261215/inputs.json'
OUT = P / 'logs/Triple_Triad_viewer/inactive-primary-bincache-preservation-20261215.json'
ARCHIVES = OUT.parent / 'inactive-primary-bincaches-preserved-20261215'
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
def digest(p):
    with p.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

if sys.argv[1:] != ['--launch']:
    print('PREPARED_ONLY: 16 inactive reproducible binary caches; no profile/journal/reference changes')
    sys.exit(0)
assert not OUT.exists(), 'Immutable preservation receipt; inspect existing progress'
inputs = json.loads(INPUT.read_text())
assert len(inputs) == 16 and sum(x['size'] for x in inputs) == 4952912832
cutoff = datetime.datetime(2026, 11, 1, tzinfo=datetime.timezone.utc).timestamp()
for item in inputs:
    path = Path(item['path'])
    stat = path.stat()
    assert path.parent.parent == P / 'decks' and path.name.endswith('.bincache')
    assert not path.is_symlink() and stat.st_size == item['size'] and stat.st_mtime_ns == item['mtime_ns']
    assert stat.st_mtime < cutoff
    assert not subprocess.check_output(['git', 'ls-files', '--', str(path.relative_to(P))], cwd=P)
    assert subprocess.run(['fuser', str(path)], capture_output=True).returncode == 1
    assert not (ARCHIVES / path.parent.name / (path.name + '.gz')).exists()

receipt = dict(owner='/root', backup='/root/continuity_backup', started=now(),
               pid=os.getpid(), driver_starttime=Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
               stage='LOSSLESS_REPRODUCIBLE_CACHE_PRESERVATION', inputs_sha256=digest(INPUT), files=[],
               profiles_journals_references_unchanged=True,
               disk_exception='Emergency recovery, not engine work: retain64MiB floor while creating one compressed HOST copy; originals untouched until roundtrip SHA plus fresh source SHA/stat and closed-file checks pass.')
def save():
    tmp = OUT.with_suffix('.json.tmp')
    tmp.write_text(json.dumps(receipt, indent=2) + '\n')
    tmp.replace(OUT)
done = False
def preserve_failed():
    if not done:
        receipt.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now())
        save()
atexit.register(preserve_failed)
save()
for item in inputs:
    path = Path(item['path'])
    archive = ARCHIVES / path.parent.name / (path.name + '.gz')
    archive.parent.mkdir(parents=True, exist_ok=True)
    temporary = Path(str(archive) + '.tmp')
    assert not temporary.exists()
    receipt.update(current_path=str(path),current_temporary=str(temporary),last_observed=now())
    save()
    original_hash = hashlib.sha256()
    with path.open('rb') as source, temporary.open('xb') as raw:
        with gzip.GzipFile(fileobj=raw, mode='wb', compresslevel=1, mtime=0) as compressed:
            while block := source.read(1024 * 1024):
                assert shutil.disk_usage(P).free >= 64 * 1024**2, 'Preserve original plus partial archive; no unlink'
                original_hash.update(block)
                compressed.write(block)
        raw.flush()
        os.fsync(raw.fileno())
    expected = original_hash.hexdigest()
    with gzip.open(temporary, 'rb') as stream:
        assert hashlib.file_digest(stream, 'sha256').hexdigest() == expected
    assert digest(path) == expected
    stat = path.stat()
    assert stat.st_size == item['size'] and stat.st_mtime_ns == item['mtime_ns']
    assert subprocess.run(['fuser', str(path)], capture_output=True).returncode == 1
    temporary.replace(archive)
    # Only this verified, regenerable cache is unlinked. The lossless HOST gzip
    # contains every original byte; source artifact siblings are left untouched.
    path.unlink()
    record = dict(item, archive=str(archive), sha256=expected,
                  gzip_sha256=digest(archive), gzip_bytes=archive.stat().st_size,
                  verified_roundtrip=True, finished=now())
    receipt['files'].append(record)
    receipt.update(last_observed=now(), host_disk_free_bytes=shutil.disk_usage(P).free)
    save()
    print(json.dumps({'preserved':path.name,'bytes':item['size'],'gzip_bytes':record['gzip_bytes'],
                      'host_disk_free_bytes':receipt['host_disk_free_bytes']}), flush=True)
receipt.update(stage='COMPLETE_LOSSLESS_PRIMARY_BINARY_CACHE_PRESERVATION',finished=now())
done = True
save()
print(json.dumps({'COMPLETE':True,'files':len(receipt['files']),
                  'raw_bytes':sum(x['size'] for x in receipt['files']),
                  'gzip_bytes':sum(x['gzip_bytes'] for x in receipt['files']),
                  'host_disk_free_bytes':shutil.disk_usage(P).free}), flush=True)
