"""Persist exact-source Windows CI terminal evidence; no engine or source work."""
import datetime,json,os,subprocess
from pathlib import Path
P=Path('/workspaces/MagicDeckTester');R=P/'.claude/worktrees/triple-viewer-readiness-codex'
O=P/'build/scratch/triple-viewer-readiness-20261215/windows-ci-49519860494';assert not O.exists();O.mkdir(parents=True)
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
start=lambda pid:Path(f'/proc/{pid}/stat').read_text().split(') ',1)[1].split()[19]
r={'owner':'/root','pid':os.getpid(),'driver_starttime':start(os.getpid()),'started':now(),'run':49519860494,'head':'65bdb057dc96ef33c22b69e0113e7509e9de11b6','source':'6b63bd916d387fd7efb42ac3a848d19021efab8b','test':'72527a521a6ff5bdbd0f5dddda29887d95047acf','stage':'PREPARED'}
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
