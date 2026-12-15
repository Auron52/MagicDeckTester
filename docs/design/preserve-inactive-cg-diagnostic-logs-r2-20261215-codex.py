"""Preserve seven inactive September diagnostic apparatus directories with paths intact.
Same byte-verified copy/symlink procedure as the completed Landfall preservation;
only fixed historical names and filenames are eligible, never references/journals.
"""
import datetime,hashlib,json,os,shutil,subprocess
from pathlib import Path
ROOT=Path('/workspaces/MagicDeckTester')
parent=ROOT/'build/scratch/preserved-host-logs-20261215-cg-diag-r2'
assert not parent.exists();parent.mkdir()
def preserve(name,expected_bytes):
    SOURCE = ROOT / 'logs/esc_diag' / name
    OUT = ROOT / 'build/scratch/preserved-host-logs-20261215-cg-diag-r2' / name
    DEST = OUT / name
    OLD = SOURCE.with_name(name + '.preservation-20261215-original')

    def now():
        return datetime.datetime.now(datetime.timezone.utc).isoformat()

    def inventory(path):
        rows = {}
        for p in sorted(path.iterdir()):
            assert p.is_file() and not p.is_symlink(), str(p)
            assert p.name in {'Creature Giving.keepmodel.exhaustive.profile.json.gz', 'Creature Giving.keepmodel.exhaustive.profile.json.gz.bincache', 'Creature Giving.profile.json', 'Creature Giving.value.json'}, p.name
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
               'scope': 'Inactive Sep3/4 diagnostic apparatus copies only; no references or journals'}

    def save(stage):
        receipt['stage'] = stage
        receipt['observed'] = now()
        (OUT / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
        print(json.dumps(receipt), flush=True)

    save('HASHING_ORIGINAL')
    before = inventory(SOURCE)
    assert len(before) == 4 and sum(r['bytes'] for r in before.values()) == expected_bytes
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
for name,size in [('ship_cap_f05', 835132124), ('ship_cap_r05', 835132145), ('ship_cap_r10f04', 835132176), ('ship_cap_r10f05', 835132176), ('ship_cap_r10f06', 835132176), ('ship_cap_r10leg', 835132146), ('ship_cap_r25', 835132146)]:
    preserve(name,size)
print(json.dumps({"COMPLETE_ALL_SEVEN":True,"preserved_bytes":5845925089,"host_free_bytes":shutil.disk_usage(ROOT).free}),flush=True)
