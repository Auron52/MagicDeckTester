"""Remove inventoried rebuildable objects only; preserve worktrees and binaries."""
import datetime, json, os
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
O = P/'build/scratch/root-container-cleanup-20261215'
m = json.loads((O/'candidate-objects.json').read_text())
root = (P/'build/wt').resolve()
files = m['files']
assert len(files) == 56028 and len(m['tree_bytes']) == 180
assert m['total_bytes'] == sum(f['bytes'] for f in files)
paths = {f['path'] for f in files}
assert len(paths) == len(files)
# Inspect actual open file descriptors and mappings before touching any object.
# A live compiler anywhere aborts this maintenance, even outside selected trees.
for proc in Path('/proc').iterdir():
    if not proc.name.isdigit(): continue
    try:
        comm = (proc/'comm').read_text().strip()
        assert comm not in {'cc1plus','cc1','clang','clang++','ninja','cmake','g++','gcc'}, (proc,comm)
        for fd in (proc/'fd').iterdir():
            try: target = os.readlink(fd)
            except (FileNotFoundError, PermissionError): continue
            assert target not in paths, ('open', proc, target)
        maps = (proc/'maps').read_text()
        for line in maps.splitlines():
            if '/' in line: assert line[line.index('/'):] not in paths, ('mapped',proc,line)
    except (FileNotFoundError, ProcessLookupError, PermissionError): continue
for f in files:
    p = Path(f['path']); rel = p.relative_to(root)
    assert rel.parts[0] not in m['excluded'] and rel.parts[1] == 'CMakeFiles'
    assert p.name.endswith(('.o','.o.d','.gch')) and not p.is_symlink()
    assert p.resolve() == p and p.is_file()
    st = p.stat()
    assert (st.st_size,st.st_mtime_ns,st.st_ino,st.st_dev,st.st_nlink) == (f['bytes'],f['mtime_ns'],f['inode'],f['dev'],1), p
out = {'started':datetime.datetime.now(datetime.timezone.utc).isoformat(),
       'stage':'DELETING_EXACT_INVENTORIED_GENERATED_OBJECTS',
       'manifest':'candidate-objects.json','count':0,'bytes':0,
       'preserved':'All binaries, source/worktree files, logs, references, profile artifacts, journals, PGO data and excluded current task trees'}
def save():
    temp=O/'cleanup-receipt.json.tmp'; temp.write_text(json.dumps(out,indent=2)+'\n');temp.replace(O/'cleanup-receipt.json')
save()
for f in files:
    p=Path(f['path']);st=p.stat()
    assert not p.is_symlink() and (st.st_size,st.st_mtime_ns,st.st_ino,st.st_dev)==(f['bytes'],f['mtime_ns'],f['inode'],f['dev'])
    p.unlink();out['count']+=1;out['bytes']+=f['bytes']
    if out['count']%1000==0: save()
assert all(not Path(f['path']).exists() for f in files)
out.update(stage='COMPLETE_EXACT_INVENTORIED_OBJECT_CLEANUP',
           finished=datetime.datetime.now(datetime.timezone.utc).isoformat())
save();print(json.dumps(out),flush=True)
