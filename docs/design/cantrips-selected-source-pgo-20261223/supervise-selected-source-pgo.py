#!/usr/bin/env python3
"""Keep a staged official PGO behind ROOT's verified waiter and admission GO."""
import datetime
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

stage = Path(sys.argv[1]).resolve()
admission = Path(sys.argv[2]).resolve()
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
pre_training_sha = sha(stage / 'pre-training-inputs.json')


def write(name, value):
    with (stage / name).open('x') as output:
        output.write(json.dumps(value, indent=2) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


write('ROOT_PARENT.json', dict(pid=os.getpid(), launcher_pid=os.getppid(), utc=utc(),
      pre_training_sha256=pre_training_sha, supervisor_sha256=sha(Path(__file__)),
      status='AWAITING_ROOT_MONITORED_GO'))
while not (stage / 'ROOT_GO.json').exists():
    time.sleep(1)
go = json.loads((stage / 'ROOT_GO.json').read_text())
assert go['parent_pid'] == os.getpid()
assert go['pre_training_sha256'] == pre_training_sha
assert go['admission_sha256'] == sha(admission)
assert sha(stage / 'pre-training-inputs.json') == pre_training_sha
# The pinned official driver independently validates exact source/qualification,
# fresh nproc, preserved outputs, memory, ownership locks and all ROOT evidence.
argv = [sys.executable, str(stage / 'driver.py'), 'run', str(stage),
        '--admission', str(admission)]
with (stage / 'launcher.stdout').open('x') as stdout, (stage / 'launcher.stderr').open('x') as stderr:
    child = subprocess.Popen(argv, cwd='/workspaces/MagicDeckTester', stdout=stdout, stderr=stderr)
    write('DRIVER_STARTED.json', dict(pid=child.pid, parent_pid=os.getpid(), utc=utc(), argv=argv,
          pre_training_sha256=pre_training_sha))
    rc = child.wait()
write('ROOT_PARENT_COMPLETE.json', dict(pid=os.getpid(), exit_code=rc, utc=utc(),
      pre_training_sha256=pre_training_sha))
raise SystemExit(rc if rc >= 0 else 1)
