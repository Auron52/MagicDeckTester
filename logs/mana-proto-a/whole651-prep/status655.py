from pathlib import Path
import datetime,json,os,time
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');meta=s/'whole651/meta.json'
edf_pid=2680249
def alive(pid):
 try:os.kill(int(pid),0);return True
 except (ProcessLookupError,PermissionError,TypeError):return False
def tail(path,n=3):
 try:
  with path.open('rb') as f:f.seek(max(0,path.stat().st_size-8192));return f.read().decode(errors='replace').splitlines()[-n:]
 except FileNotFoundError:return []
def rss(pid):
 try:
  return next(int(l.split()[1]) for l in Path(f'/proc/{pid}/status').read_text().splitlines() if l.startswith('VmRSS:'))/1048576
 except (FileNotFoundError,StopIteration):return None
deadline=time.monotonic()+7200;last=None
while True:
 d=json.loads(meta.read_text());state=d['status'];pid=d.get('driver_pid');live=alive(pid)
 try:edf_cmd=Path(f'/proc/{edf_pid}/cmdline').read_bytes()
 except FileNotFoundError:edf_cmd=b''
 edf_live=alive(edf_pid) and b'mtg-i79-pgo' in edf_cmd and b'edf565.json' in edf_cmd
 main_active=live or state in ['RUNNING','ENGINE_COMPLETE','ANALYZING']
 changed=state!=last and (state in ['FAILED','ENGINE_COMPLETE','COMPLETE','FAILED_ANALYSIS'] or not live)
 if time.monotonic()>=deadline or changed:
  print(json.dumps(dict(owner='Codex root mana goal, private mana-proto-a worktree; session-only timer655',utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),whole651=dict(status=state,driver_pid=pid,driver_alive=live,engine_pid=d.get('engine_pid'),engine_rss_gb=rss(d.get('engine_pid')),workers=d.get('workers'),last_summaries=tail(s/'whole651/batch.out')),edf565=dict(pid=edf_pid,alive=edf_live,rss_gb=rss(edf_pid),last_heartbeat=tail(s/'edf565.err',2)))),flush=True)
  if time.monotonic()>=deadline:deadline+=7200
 last=state
 if not main_active and not edf_live:break
 time.sleep(30)
print('timer655 complete: both watched chains terminal',flush=True)
