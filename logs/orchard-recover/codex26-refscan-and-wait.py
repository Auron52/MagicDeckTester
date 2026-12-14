"""Mandatory read-only global reference protection scan with exact completion waiter."""
import datetime,json,os,select,subprocess
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');W=Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
def emit(kind,**kw):
 r={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'kind':kind,'waiter_pid':os.getpid(),**kw}
 with (S/'codex26-final-refscan-status.jsonl').open('a') as out:out.write(json.dumps(r)+'\n')
 print(json.dumps(r),flush=True)
assert not(S/'codex26-final-refscan.DONE').exists()
with (S/'codex26-final-refscan.out').open('w') as out:
 p=subprocess.Popen(['python3','scripts/check_references_safe.py'],cwd=W,stdin=subprocess.DEVNULL,stdout=out,stderr=subprocess.STDOUT)
 fd=os.pidfd_open(p.pid);poll=select.poll();poll.register(fd,select.POLLIN);(S/'codex26-final-refscan-engine.pid').write_text(str(p.pid)+'\n');emit('REFERENCE_SCAN_EXACT_PIDFD_READY',checker=p.pid)
 while not poll.poll(1000):pass
 rc=p.wait();os.close(fd);(S/'codex26-final-refscan.DONE').write_text(str(rc)+'\n');emit('REFERENCE_SCAN_TERMINAL',checker=p.pid,rc=rc,tail='\n'.join((S/'codex26-final-refscan.out').read_text().splitlines()[-4:]));raise SystemExit(rc)
