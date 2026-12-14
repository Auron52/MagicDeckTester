import datetime,hashlib,json,os,select,subprocess
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');Q=S/'codex25-validation-review';W=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
def emit(kind,**kw):
 r=dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),kind=kind,waiter_pid=os.getpid(),**kw)
 with (S/'codex26-census-r2-completion.jsonl').open('a') as f:f.write(json.dumps(r)+'\n')
 print(json.dumps(r),flush=True)
assert hashlib.sha256((Q/'followups-r2.py').read_bytes()).hexdigest()=='ce425ab903a54f35f0166810c8289574081b643a35a722d85dd304a6987597cc'
assert not (S/'codex26-census-r2').exists()
fd=os.pidfd_open(os.getpid());poll=select.poll();poll.register(fd,select.POLLIN);assert not poll.poll(0);os.close(fd)
with (S/'codex26-census-r2-launcher.out').open('w') as out:
 p=subprocess.Popen(['python3',str(Q/'followups-r2.py'),'census','--launch'],cwd=W,stdin=subprocess.DEVNULL,stdout=out,stderr=subprocess.STDOUT,start_new_session=True)
 fd=os.pidfd_open(p.pid);poll=select.poll();poll.register(fd,select.POLLIN)
 (S/'codex26-census-r2-launcher.pid').write_text(str(p.pid)+'\n');emit('CENSUS_EXACT_LAUNCHER_PIDFD_READY',launcher=p.pid)
 while not poll.poll(1000):pass
 rc=p.wait();os.close(fd);emit('CENSUS_LAUNCHER_TERMINAL',launcher=p.pid,rc=rc,status=(S/'codex26-census-r2.status').read_text())
 raise SystemExit(rc)
