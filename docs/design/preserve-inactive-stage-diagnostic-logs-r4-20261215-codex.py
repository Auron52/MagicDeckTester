"""Preserve inactive September staged diagnostic apparatus with original paths intact.
Same byte-verified copy/symlink procedure as the completed Landfall preservation;
only fixed historical names and filenames are eligible, never references/journals.
"""
import datetime,hashlib,json,os,shutil,subprocess
from pathlib import Path
ROOT=Path('/workspaces/MagicDeckTester')
parent=ROOT/'build/scratch/preserved-host-logs-20261215-stage-diag-r4'
assert not parent.exists();parent.mkdir()
def preserve(name,expected_bytes):
    SOURCE = ROOT / 'logs/esc_diag' / name
    OUT = ROOT / 'build/scratch/preserved-host-logs-20261215-stage-diag-r4' / name
    DEST = OUT / name
    OLD = SOURCE.with_name(name + '.preservation-20261215-original')

    def now():
        return datetime.datetime.now(datetime.timezone.utc).isoformat()

    def inventory(path):
        rows = {}
        for p in sorted(path.rglob('*')):
            if p.is_dir():
                assert not p.is_symlink()
                continue
            assert p.is_file() and not p.is_symlink(), str(p)
            rel = p.relative_to(path)
            assert len(rel.parts) == 2 and rel.parts[0] in {'Anti-Lifegain','burn','Creature Giving','Dragonstorm','FiveColour','Goblins','Hinata2','StompySurprise','treasure_hunt'}, str(rel)
            assert p.name in {rel.parts[0] + suffix for suffix in ('.cod','.txt','.escgate.json','.keepmodel.exhaustive.profile.json.gz','.keepmodel.exhaustive.profile.json.gz.bincache','.profile.json','.value.json','.value.DISABLED.json','.keepmodel.gencache.json','.eval.json')}, str(rel)
            assert not p.name.endswith('.journal'), 'An active journal is never eligible'
            assert p.stat().st_mtime < 1793491200, 'Only pre-November files are eligible'
            with p.open('rb') as f:
                digest = hashlib.file_digest(f, 'sha256').hexdigest()
            rows[str(p.relative_to(path))] = {'bytes': p.stat().st_size, 'sha256': digest}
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
               'scope': 'Inactive Sep4 staged diagnostic apparatus copies only; no references or journals'}

    def save(stage):
        receipt['stage'] = stage
        receipt['observed'] = now()
        (OUT / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
        print(json.dumps(receipt), flush=True)

    save('HASHING_ORIGINAL')
    before = inventory(SOURCE)
    assert len(before) == 49 and sum(r['bytes'] for r in before.values()) == expected_bytes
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
    assert {str(p.relative_to(OLD)) for p in OLD.rglob('*') if p.is_file()} == set(before)
    for name in before:
        (OLD / name).unlink()
    for directory in sorted((p for p in OLD.rglob('*') if p.is_dir()), key=lambda p: len(p.parts), reverse=True):
        directory.rmdir()
    OLD.rmdir()
    assert SOURCE.is_symlink() and SOURCE.resolve() == DEST.resolve()
    assert inventory(SOURCE) == before
    receipt.update(file_count=len(before), preserved_bytes=sum(r['bytes'] for r in before.values()),
                   host_free_bytes=shutil.disk_usage(ROOT).free, finished=now(),
                   returncode=0, original_path_all_bytes_verified=True)
    save('COMPLETE_VERIFIED_PRESERVATION')
items = [('stage', 2842648416)]
for name,size in items:
    preserve(name,size)
print(json.dumps({"COMPLETE_STAGED_DIAGNOSTIC":True,"preserved_bytes":sum(size for _,size in items),"host_free_bytes":shutil.disk_usage(ROOT).free}),flush=True)
