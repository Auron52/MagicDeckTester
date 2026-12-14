"""Visible active-turn observer for real ownership and two-hour timer fires."""
import datetime,json,os,time
from pathlib import Path
S=Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
files=[S/'codex23-owner6-30m.jsonl',S/'codex23-owner6-2h.jsonl'];seen=set()
def emit(kind,**kw):
 row={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'kind':kind,'observer_pid':os.getpid(),**kw}
 with (S/'codex26-owner6-timer-observer.jsonl').open('a') as out:out.write(json.dumps(row)+'\n')
 print(json.dumps(row),flush=True)
emit('TIMER_OBSERVER_READY')
# Replay the most recent real fire once, then deliver every subsequent fire.
for p in files:
 rows=[json.loads(x) for x in p.read_text().splitlines() if x.strip()]
 fires=[r for r in rows if r['kind']=='STATUS_FIRE']
 for r in fires[:-1]:seen.add((p.name,r['utc']))
while True:
 for p in files:
  for x in p.read_text().splitlines():
   r=json.loads(x)
   if r['kind']=='STATUS_FIRE' and (p.name,r['utc']) not in seen:
    seen.add((p.name,r['utc']));emit('ACTUAL_TIMER_FIRE',timer_file=p.name,timer_pid=r['pid'],actual_fire_utc=r['utc'],jobs=r.get('jobs',{}))
 time.sleep(1)
