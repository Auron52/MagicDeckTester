"""ROOT parent: hold required locks, await explicit monitored GO, then run cost."""
from pathlib import Path
import datetime, fcntl, hashlib, json, os, subprocess, sys, time

root=Path('/workspaces/MagicDeckTester')
stage=Path(sys.argv[1]).resolve()
admission=Path(sys.argv[2]).resolve()
assert stage.is_dir() and (stage/'STAGED.json').is_file()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
stage_sha=sha(stage/'STAGED.json')
parent_path=stage/'ROOT_PARENT.json'
assert not parent_path.exists() and not (stage/'STARTED.json').exists()
locks=[]
paths=[root/'build/heavy.lock',root/'build/cantrips-next-big.lock',root/'build/cantrips-tail-next-big.lock']
for path in paths:
    f=path.open('a');fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB);locks.append(f)
plan=dict(status='PARENT_LOCKS_HELD_AWAITING_MONITORED_GO',
    utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),pid=os.getpid(),
    stage_sha256=stage_sha,held_lock_paths=list(map(str,paths)),
    admission=str(admission),go_path=str(stage/'ROOT_GO.json'),
    scope='No engine yet. ROOT must verify actual completion waiter, separate2h/owner timers, backup and fresh resource admission before GO. Locks held through actual child completion.')
with parent_path.open('x') as f:f.write(json.dumps(plan,indent=2)+'\n')
print(json.dumps(plan),flush=True)
while not (stage/'ROOT_GO.json').exists():time.sleep(1)
go=json.loads((stage/'ROOT_GO.json').read_text())
adm=json.loads(admission.read_text())
assert go['owner']=='/root' and go['parent_pid']==os.getpid() and go['stage_sha256']==stage_sha
assert go['admission_sha256']==sha(admission) and adm['stage_sha256']==stage_sha
assert adm['additional_global_heavy_lock']==str(paths[0])
assert adm['root_parent_pid']==os.getpid() and adm['admitted'] is True
assert sha(stage/'STAGED.json')==stage_sha
env={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','PGO_','DOCTEST_','LD_','MALLOC_','GLIBC_TUNABLES'))}
result=subprocess.run([sys.executable,str(stage/'driver.py'),'run',str(stage),'--admission',str(admission)],cwd=root,env=env)
receipt=dict(exit_code=result.returncode,normal_exit=result.returncode>=0,
    utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),pid=os.getpid(),
    stage_sha256=stage_sha,admission_sha256=sha(admission),held_lock_paths=list(map(str,paths)))
with (stage/'ROOT_PARENT_COMPLETE.json').open('x')as f:f.write(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt),flush=True)
raise SystemExit(result.returncode if result.returncode>=0 else 1)
