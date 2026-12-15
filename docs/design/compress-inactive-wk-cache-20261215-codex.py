"""Losslessly archive only inventoried inactive historical screening stderr on HOST.

Raw stderr becomes <original>.preserved-20261215.gz after round-trip SHA review.
Only old screening stderr and one reproducible binary CACHE of an existing host profile; no reference, raw artifact, journal, source, or active file.
"""
from pathlib import Path
import datetime,gzip,hashlib,json,os,shutil,subprocess
P=Path('/workspaces/MagicDeckTester')
I=P/'build/scratch/triple-viewer-readiness-20261215/inactive-wk-cg-cache-inventory.json'
O=P/'logs/Triple_Triad_viewer/inactive-wk-cache-preservation-20261215.json'
assert not O.exists()
rows=json.loads(I.read_text());assert len(rows)==64 and sum(x['bytes']for x in rows)==1607159435
digest=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
def unopened(p):
 for pd in Path('/proc').iterdir():
  if not pd.name.isdigit():continue
  try:fds=list((pd/'fd').iterdir())
  except OSError:continue
  for fd in fds:
   try:target=os.readlink(fd)
   except OSError:continue
   assert target!=str(p),(pd.name,p)
r={'owner':'/root','started':datetime.datetime.now(datetime.timezone.utc).isoformat(),
   'inventory_sha256':digest(I),'stage':'ARCHIVING_INACTIVE_SCREENING_STDERR',
   'rows':[],'no_references_raw_artifacts_or_journals':True}
def save():
 O.parent.mkdir(parents=True,exist_ok=True);q=O.with_suffix('.tmp');q.write_text(json.dumps(r,indent=2)+'\n');q.replace(O)
save()
for row in rows:
 p=P/row['path'];z=p.with_name(p.name+'.preserved-20261215.gz')
 assert ((p.parent==P/'logs/wk_screen/out' and p.name.startswith('floor_') and p.suffix=='.err') or p==P/'logs/emul_screen/tmpdeck/cg_nl/Creature Giving.keepmodel.exhaustive.profile.json.gz.bincache') and not p.is_symlink()
 assert p.stat().st_size==row['bytes'] and p.stat().st_mtime==row['mtime']<1793491200
 assert not z.exists() and not subprocess.check_output(['git','ls-files','--',str(p)],cwd=P,text=True).strip()
 unopened(p);before=digest(p)
 with p.open('rb')as src,z.open('xb')as dest:
  with gzip.GzipFile(filename='',mode='wb',fileobj=dest,mtime=0,compresslevel=6)as gz:shutil.copyfileobj(src,gz)
 with gzip.open(z,'rb')as f:assert hashlib.file_digest(f,'sha256').hexdigest()==before
 assert digest(p)==before;unopened(p)
 r['rows'].append(dict(row,original_sha256=before,archive=str(z),archive_sha256=digest(z),archive_bytes=z.stat().st_size))
 save();p.unlink()
 print(json.dumps({'archived':str(p.relative_to(P)),'raw_bytes':row['bytes'],'gzip_bytes':z.stat().st_size}),flush=True)
r.update(stage='COMPLETE_LOSSLESS_HOST_ARCHIVES',finished=datetime.datetime.now(datetime.timezone.utc).isoformat(),
         raw_bytes=sum(x['bytes']for x in rows),gzip_bytes=sum(x['archive_bytes']for x in r['rows']),
         host_free_bytes=shutil.disk_usage(P).free,returncode=0)
save();print(json.dumps({k:v for k,v in r.items()if k!='rows'}),flush=True)
