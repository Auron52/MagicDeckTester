from pathlib import Path
import datetime,json,os,time
stage=Path(__file__).resolve().parent;due=time.time()+7200
def save():
 (stage/'ROOT_2H_NEXT.json').write_text(json.dumps(dict(pid=os.getpid(),next_utc=datetime.datetime.fromtimestamp(due,datetime.timezone.utc).isoformat(),interval_seconds=7200))+'\n')
save();print('ISOLATED_NOTRADE_PROBE_CI_SEPARATE_2H_ARMED',os.getpid(),flush=True)
while not (stage/'launcher-exit.json').exists():
 time.sleep(min(15,max(0,due-time.time())))
 if time.time()<due:continue
 fire=dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),notice='ROOT check actual hosted isolated original-fixture diagnostic WindowsCI status and advance; no local engine or source change.')
 with (stage/'ROOT_2H_FIRES.jsonl').open('a') as f:f.write(json.dumps(fire)+'\n')
 print(json.dumps(fire),flush=True);due=time.time()+7200;save()
print('ISOLATED_NOTRADE_PROBE_CI_ACTUAL_HOST_EXIT_TIMER_RETIRED',flush=True)
