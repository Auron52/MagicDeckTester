"""Retire only the owned R1 wrapper after proven default Release success."""
import datetime,fcntl,hashlib,importlib.util,json,os,shutil,signal,subprocess,time
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');R=P/'.claude/worktrees/triple-viewer-readiness-codex'
O=P/'build/scratch/triple-viewer-readiness-20261215/native-r1';D=O/'release-reviewed'
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('transition_guard',H);g=importlib.util.module_from_spec(spec);spec.loader.exec_module(g)
r=json.loads((O/'receipt.json').read_text());log=(O/'build.log').read_text()
assert r['driver_pid']==640117 and r['driver_starttime']=='78190009'
assert r['child_pid']==640300 and r['child_starttime']=='78190644'
assert r['stage']=='RUNNING_OFFICIAL_RELEASE_AND_EXPLICIT_UNIT_BUILD'
assert log.count('>>> done: build/Release/  (config=Release, optimized)')==1
assert log.count('>>> build: staging heavy Release objects on 1 job')>=2,'Second command not begun; no proof first returned0'
assert not D.exists(),'Immutable transition evidence already exists'
D.mkdir()
for key,want in r['trees'].items():
 assert subprocess.check_output(['git','rev-parse','HEAD:'+key],cwd=R,text=True).strip()==want
assert not subprocess.check_output(['git','status','--porcelain','--','src','test','scripts'],cwd=R,text=True).strip()
assert all(sha(Path(p))==h for p,h in r['pins'].items())
images={}
for name in ('mtg','mtg-analyze'):
 source=R/'build/Release'/name;dest=D/name
 assert source.stat().st_mtime>=datetime.datetime.fromisoformat(r['started']).timestamp()
 shutil.copy2(source,dest);assert sha(dest)==sha(source)
 images[name]={'snapshot':str(dest),'sha256':sha(dest),'build_path':str(source.resolve()),'mtime_ns':source.stat().st_mtime_ns}
shutil.copy2(O/'build.log',D/'release-and-unit-start.log')
shutil.copy2(O/'receipt.json',D/'running-r1-receipt.json')
intent={'stage':'INTENTIONAL_OWN_DEVELOPMENT_WRAPPER_TRANSITION_AFTER_RELEASE_SUCCESS','time':datetime.datetime.now(datetime.timezone.utc).isoformat(),'reason':'Root explicitly admitted phase transition to release BIG for final combined PGO. First official default Release completed normally; second explicit-unit command began under set-e. Full unit build is NOT complete.','images':images,'trees':r['trees'],'pins':r['pins'],'release_log_sha256':sha(D/'release-and-unit-start.log'),'driver_pid':r['driver_pid'],'driver_starttime':r['driver_starttime'],'child_sid':r['child_pid'],'child_starttime':r['child_starttime']}
q=O/'intentional-release-phase-transition.json';q.write_text(json.dumps(intent,indent=2)+'\n')
fd=os.pidfd_open(r['driver_pid'])
s=Path(f"/proc/{r['driver_pid']}/stat").read_text().split(') ',1)[1].split();assert s[19]==r['driver_starttime'] and s[0]!='Z'
signal.pidfd_send_signal(fd,signal.SIGTERM);os.close(fd)
while True:
 try:s=Path(f"/proc/{r['driver_pid']}/stat").read_text().split(') ',1)[1].split()
 except FileNotFoundError:break
 if s[0]=='Z':break
 assert s[19]==r['driver_starttime'];time.sleep(.2)
while g.session_members(r['child_pid']):time.sleep(.2)
with (P/'build/scratch/claude_box.lock').open('a') as lock:
 fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB);fcntl.flock(lock,fcntl.LOCK_UN)
intent.update(owned_session_empty=True,big_released=True,r1_interrupted_receipt=json.loads((O/'receipt.json').read_text()),finished=datetime.datetime.now(datetime.timezone.utc).isoformat())
q.write_text(json.dumps(intent,indent=2)+'\n')
print(json.dumps({k:v for k,v in intent.items() if k not in ('pins','r1_interrupted_receipt')}),flush=True)
