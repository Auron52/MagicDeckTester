"""Snapshot a verified current build and run its fresh native target once."""
import argparse, datetime, hashlib, json, os
from pathlib import Path
import shutil, subprocess

parser=argparse.ArgumentParser()
parser.add_argument('--build-receipt',type=Path,required=True)
args=parser.parse_args()
P=Path('/workspaces/MagicDeckTester')
B=args.build_receipt.resolve().parent
assert B.is_relative_to(P/'build/scratch/claude-orchard/current-recovery-20261216')
r=json.loads(args.build_receipt.read_text())
assert r['stage']=='DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS' and r['returncode']==0
W=Path(r['worktree'])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
def frozen():
    for key in ('src','test'):
        actual=subprocess.check_output(['git','rev-parse','HEAD:'+key],cwd=W,text=True).strip()
        assert actual==r['source' if key=='src' else 'test']
    assert not subprocess.check_output(['git','status','--porcelain','--','src','test'],cwd=W,text=True).strip()
frozen()
receipt=B/'native.json'
assert not receipt.exists(), 'Preserve and review earlier results'
for name,value in r['binaries'].items():
    src=Path(value['path']);dst=B/(name+'.run')
    assert sha(src)==value['sha256'] and not dst.exists()
    shutil.copy2(src,dst);dst.chmod(0o555)
    assert sha(dst)==value['sha256']
command=['bash',str(P/'scripts/box_lane.sh'),'--slots','1','--cap-gb','4',
         '--',str(B/'mtg-regression-test.run')]
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','H_','MULLGEN_'))}
d=dict(owner='/root',pid=os.getpid(),stage='RUNNING_FRESH_NATIVE_UNITS',started=now(),
       source=r['source'],test=r['test'],command=command,adopted=False,
       sha256=r['binaries']['mtg-regression-test']['sha256'])
with (B/'native.log').open('w') as log:
    child=subprocess.Popen(command,cwd=W,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
    d.update(child_pid=child.pid,child_starttime=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19])
    receipt.write_text(json.dumps(d,indent=2)+'\n');print(json.dumps(d),flush=True)
    rc=child.wait()
frozen()
d.update(returncode=rc,finished=now(),stage='NATIVE_UNIT_RESULT_REQUIRES_REVIEW',log_sha256=sha(B/'native.log'))
receipt.write_text(json.dumps(d,indent=2)+'\n');print(json.dumps(d),flush=True)
raise SystemExit(rc)
