"""Separate recurring status timer; completion and advancement remain ROOT-owned."""
import datetime
import json
import os
from pathlib import Path
import sys
import time

stage = Path(sys.argv[1]).resolve()
assert stage.is_dir()
due = time.time() + 7200


def save():
    (stage / 'ROOT_2H_NEXT.json').write_text(json.dumps(dict(
        pid=os.getpid(), next_utc=datetime.datetime.fromtimestamp(
            due, datetime.timezone.utc).isoformat(), interval_seconds=7200)) + '\n')


save()
print('CURRENT_COST_DIAGNOSTIC_2H_ARMED', os.getpid(), flush=True)
while not (stage / 'launcher-exit.json').exists():
    time.sleep(min(15, max(0, due - time.time())))
    if time.time() < due:
        continue
    fire = dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                stage=str(stage), notice='ROOT inspect two-game diagnostic, samples, resources and ownership. '
                'Continue both games to normal completion; no game timeout or success inferred from partial output.')
    with (stage / 'ROOT_2H_FIRES.jsonl').open('a') as output:
        output.write(json.dumps(fire) + '\n')
    print(json.dumps(fire), flush=True)
    due = time.time() + 7200
    save()
print('CURRENT_COST_DIAGNOSTIC_TIMER_RETIRED', flush=True)
