#!/usr/bin/env python3
"""Separate two-hour status timer for official PGO staging/build/training."""
import datetime
import json
import os
from pathlib import Path
import sys
import time

stage = Path(sys.argv[1]).resolve()
due = time.time() + 7200


def save():
    (stage / 'ROOT_2H_NEXT.json').write_text(json.dumps(dict(
        pid=os.getpid(), interval_seconds=7200,
        next_utc=datetime.datetime.fromtimestamp(due, datetime.timezone.utc).isoformat())) + '\n')


save()
print('SELECTED_SOURCE_PGO_SEPARATE_2H_ARMED', os.getpid(), flush=True)
while not any((stage / name).exists() for name in ('launcher-exit.json', 'ROOT_STAGING_ABORTED.json')):
    time.sleep(min(15, max(0, due - time.time())))
    if time.time() < due:
        continue
    fire = dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
        notice='ROOT inspect exact-source staging/build/training progress, ownership, resources and actual exits; qualify actual official PGO0 before full cost comparison.')
    with (stage / 'ROOT_2H_FIRES.jsonl').open('a') as output:
        output.write(json.dumps(fire) + '\n')
    print(json.dumps(fire), flush=True)
    due = time.time() + 7200
    save()
print('SELECTED_SOURCE_PGO_TIMER_RETIRED', flush=True)
