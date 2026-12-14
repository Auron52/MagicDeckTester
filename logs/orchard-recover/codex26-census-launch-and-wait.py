import datetime,hashlib,json,os,select,subprocess
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');Q=S/'codex25-validation-review';W=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
def emit(kind,**kw):
 r=dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),kind=kind,waiter_pid=os.getpid(),**kw)
 with (S/'codex26-census-completion.jsonl').open('a') as f:f.write(json.dumps(r)+'\n')
 print(json.dumps(r),flush=True)
assert hashlib.sha256((Q/'followups.py').read_bytes()).hexdigest()=='ad82b4cc50695bb4c4874880a866981448e47a31746a28a904c4bdea980401d7'
assert not (S/'codex22-census').exists()
fd=os.pidfd_open(os.getpid());poll=select.poll();poll.register(fd,select.POLLIN);assert not poll.poll(0);os.close(fd)
with (S/'codex26-census-launcher.out').open('w') as out:
 p=subprocess.Popen(['python3',str(Q/'followups.py'),'census','--launch'],cwd=W,stdin=subprocess.DEVNULL,stdout=out,stderr=subprocess.STDOUT,start_new_session=True)
 fd=os.pidfd_open(p.pid);poll=select.poll();poll.register(fd,select.POLLIN)
 (S/'codex26-census-launcher.pid').write_text(str(p.pid)+'\n');emit('CENSUS_EXACT_LAUNCHER_PIDFD_READY',launcher=p.pid)
 while not poll.poll(1000):pass
 rc=p.wait();os.close(fd);emit('CENSUS_LAUNCHER_TERMINAL',launcher=p.pid,rc=rc,status=(S/'codex22-census.status').read_text())
 raise SystemExit(rc)
