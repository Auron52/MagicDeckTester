"""Separate recurring2h status timer; no engine or advancement by itself."""
from pathlib import Path
import datetime, json, os, sys, time

stage=Path(sys.argv[1]).resolve()
assert stage.is_dir()
due=time.time()+7200
def save():
    value=dict(pid=os.getpid(),next_utc=datetime.datetime.fromtimestamp(due,datetime.timezone.utc).isoformat(),interval_seconds=7200)
    (stage/'ROOT_2H_NEXT.json').write_text(json.dumps(value)+'\n')
save();print('SELECTED_EARLY_COST_SEPARATE_2H_ARMED',os.getpid(),flush=True)
while not (stage/'launcher-exit.json').exists():
    time.sleep(min(15,max(0,due-time.time())))
    if time.time()<due:continue
    fire=dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),stage=str(stage),
        notice='ROOT inspect actual process/outcomes/resources/ownership; advance actual completed stage, preserve full1700 fixed cohort. No success inferred from partial files.')
    with (stage/'ROOT_2H_FIRES.jsonl').open('a')as f:f.write(json.dumps(fire)+'\n')
    print(json.dumps(fire),flush=True);due=time.time()+7200;save()
print('SELECTED_EARLY_COST_ACTUAL_LAUNCHER_EXIT_TIMER_RETIRED',flush=True)
