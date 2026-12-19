"""Persist exact-source Windows CI terminal evidence; no engine or source work."""
import datetime,json,os,subprocess
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');R=P/'.claude/worktrees/coin-menu-bound-codex'
O=P/'build/scratch/codex-coin-menu-bound/windows-ci-49509156338';assert not O.exists();O.mkdir(parents=True)
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
start=lambda pid:Path(f'/proc/{pid}/stat').read_text().split(') ',1)[1].split()[19]
r={'owner':'/root','pid':os.getpid(),'driver_starttime':start(os.getpid()),'started':now(),'run':49509156338,'head':'765961a60ad9c56aea10f0750a5e952d46ac8a55','source':'e9c42b3882477bd3afcfa90235f7724f636b6e6b','test':'c0c30e5669214c6c80f4ae0186f705d050ceaa16','stage':'PREPARED'}
def save(): (O/'receipt.json').write_text(json.dumps(r,indent=2)+'\n')
with (O/'watch.log').open('w') as log:
 c=subprocess.Popen(['gh','run','watch',str(r['run']),'--interval','60','--exit-status'],cwd=R,stdout=log,stderr=subprocess.STDOUT)
 r.update(stage='WATCHING',child_pid=c.pid,child_starttime=start(c.pid));save();print(json.dumps(r),flush=True);r['watch_returncode']=c.wait()
raw=subprocess.check_output(['gh','run','view',str(r['run']),'--json','headSha,status,conclusion,jobs'],cwd=R,text=True)
(O/'terminal.json').write_text(raw);d=json.loads(raw);assert d['headSha']==r['head'] and d['status']=='completed'
r.update(stage='TERMINAL_REQUIRES_REVIEW',finished=now(),conclusion=d['conclusion']);save()
assert r['watch_returncode']==0 and d['conclusion']=='success'
steps={s['name']:s['conclusion'] for j in d['jobs'] for s in j['steps']}
for name in ('Build (Release)','Unit tests','Viewer line-build check','Viewer reference-safety check'):assert steps[name]=='success'
r.update(stage='COMPLETE_CI_SUCCESS_REQUIRES_SOURCE_SCOPED_REPORT');save();print(json.dumps(r),flush=True)
