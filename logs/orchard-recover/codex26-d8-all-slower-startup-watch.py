"""Read-only actual child/first heartbeat observer; never launches/retries an engine."""
import datetime, json, os, select, time
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard');D=S/'codex26-d8-all-slower'
def emit(kind,**kw):
 r={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'kind':kind,'observer_pid':os.getpid(),**kw}
 with (S/'codex26-d8-all-slower-startup.jsonl').open('a') as f:f.write(json.dumps(r)+'\n')
 print(json.dumps(r),flush=True)
emit('READ_ONLY_ACTUAL_STARTUP_OBSERVER_READY')
while not (D/'verified-child-environment.json').exists() or not (D/'maps.txt').exists():
 if (S/'codex26-d8-all-slower.status').exists() and 'DONE rc=' in (S/'codex26-d8-all-slower.status').read_text():
  emit('PARENT_TERMINAL_BEFORE_INDEPENDENT_LIVE_CHECK');raise SystemExit(0)
 time.sleep(1)
pid=int((D/'engine.pid').read_text());meta=json.loads((D/'provenance.json').read_text())
try:
 fd=os.pidfd_open(pid);poll=select.poll();poll.register(fd,select.POLLIN);assert not poll.poll(0)
 assert sorted(os.sched_getaffinity(pid))==meta['affinity']
 env={}
 for x in (Path('/proc')/str(pid)/'environ').read_bytes().split(b'\0'):
  if b'=' in x:
   k,v=x.decode().split('=',1)
   if k.startswith('MTG_') or k in ('LD_PRELOAD','MALLOC_CONF'):
    assert k not in env;env[k]=v
 assert env==meta['environment']
 cmd=(Path('/proc')/str(pid)/'cmdline').read_bytes().decode().strip('\0').split('\0');assert cmd==meta['command']
 assert 'libjemalloc' in (Path('/proc')/str(pid)/'maps').read_text()
 assert not poll.poll(0)
 emit('INDEPENDENT_ACTUAL_CHILD_ENV_AFFINITY_COMMAND_ALLOCATOR_VERIFIED',engine=pid,actual_environment=env,affinity=meta['affinity'],command=cmd)
except (FileNotFoundError,ProcessLookupError):
 emit('CHILD_ALREADY_TERMINAL_NO_INDEPENDENT_LIVE_CLAIM',engine=pid);raise SystemExit(0)
seen=set()
while True:
 if (D/'err.txt').exists():
  for line in (D/'err.txt').read_text(errors='replace').splitlines():
   if '[batch] heartbeat:' in line and line not in seen:
    seen.add(line);emit('ACTUAL_HEARTBEAT',engine=pid,line=line)
    # Heartbeat every10m, plus final; either first actual heartbeat or exact
    # normal terminal will end this read-only observer.
    if 'workers=' in line or 'busy' in line:os.close(fd);raise SystemExit(0)
 if poll.poll(1000):
  emit('EXACT_CHILD_PIDFD_TERMINAL',engine=pid);os.close(fd);raise SystemExit(0)
