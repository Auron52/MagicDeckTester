import datetime,json,os,time
from pathlib import Path
o=Path(__file__).resolve().parent;due=time.time()+7200
(o/'onplay-test-windows-ci-2h-watch.pid').write_text(str(os.getpid())+'\n')
def save():
 (o/'onplay-test-windows-ci-2h-watch.NEXT.json').write_text(json.dumps({'pid':os.getpid(),'next_utc':datetime.datetime.fromtimestamp(due,datetime.timezone.utc).isoformat(),'interval_seconds':7200})+'\n')
save();print('LETHAL_RESPONSE_BUILD_SEPARATE_2H_ARMED',os.getpid(),flush=True)
while not (o/'onplay-test-windows-ci.wrapper.rc').exists():
 time.sleep(15)
 if time.time()<due:continue
 fire={'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'notice':'ROOT inspect private andcopy fresh functionalqualifications; preserve negative evidence and fix actualfailures; all source/test remainfrozen through respective qualification.'}
 with (o/'onplay-test-windows-ci-2h-watch.FIRES.jsonl').open('a') as f:f.write(json.dumps(fire)+'\n')
 print(json.dumps(fire),flush=True);due=time.time()+7200;save()
print('LETHAL_RESPONSE_BUILD_COMPLETED_SEPARATE_TIMER_RETIRED',flush=True)
