#!/usr/bin/env python3
"""ROOT-supervised official development build plus exact functional qualifier."""
import datetime
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

stage = Path(sys.argv[1]).resolve()
private = Path('/workspaces/MagicDeckTester/.claude/worktrees/cantrips-convergence-20261222-codex')
out = stage.parent
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
stage_sha = sha(stage / 'STAGED.json')
st = json.loads((stage / 'STAGED.json').read_text())


def write(name, value):
    with (stage / name).open('x') as stream:
        stream.write(json.dumps(value, indent=2) + '\n')


def utc():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


write('ROOT_PARENT.json', dict(pid=os.getpid(), lane_wrapper_pid=os.getppid(),
      utc=utc(), stage_sha256=stage_sha, runner_sha256=sha(Path(__file__)),
      status='AWAITING_ROOT_MONITORED_GO'))
while not (stage / 'ROOT_GO.json').exists():
    time.sleep(1)
adm = json.loads((stage / 'ADMISSION.json').read_text())
go = json.loads((stage / 'ROOT_GO.json').read_text())
assert go['parent_pid'] == os.getpid() and go['stage_sha256'] == stage_sha
assert go['admission_sha256'] == sha(stage / 'ADMISSION.json')
assert adm['admitted'] is True and adm['workers'] == 1 and adm['owner'] == '/root'
assert adm['actual_nproc'] == int(subprocess.check_output(['nproc'], text=True))
assert os.environ['MTG_LANE_SLOTS'] == '1'
for key in ('completion_waiter_evidence', 'separate_two_hour_timer_evidence',
            'ownership_timer_evidence', 'same_type_backup', 'box_load_evidence'):
    assert adm[key]
for rel, expected in st['runtime_pins'].items():
    assert sha(private / rel) == expected, rel
assert sha(out / 'empty-pass-copy-v4-build.STAGED.json') == stage_sha
qualifier = out / 'qualify-empty-pass-copy-v4.py'
assert sha(qualifier) == st['qualifier_sha256']
env = {k: v for k, v in os.environ.items() if not k.startswith(('MTG_', 'DOCTEST_', 'PGO_'))}
env.update(MTG_BUILD_STAGED='1', MTG_BUILD_JOBS='1')
argv = ['./build.sh', 'release', '--', '--target', 'mtg', 'mtg-analyze',
        'mtg-cantrips-test', 'mtg-regression-test', 'mtg-test']
write('STARTED.json', dict(utc=utc(), stage_sha256=stage_sha, argv=argv, cwd=str(private),
      env={k: v for k, v in env.items() if k.startswith('MTG_')}))
with (stage / 'build.stdout').open('x') as stdout, (stage / 'build.stderr').open('x') as stderr:
    child = subprocess.Popen(argv, cwd=private, env=env, stdout=stdout, stderr=stderr)
    write('BUILD_STARTED.json', dict(pid=child.pid, parent_pid=os.getpid(), utc=utc(), argv=argv))
    rc = child.wait()
write('BUILD_EXIT.json', dict(pid=child.pid, exit_code=rc, utc=utc(), stage_sha256=stage_sha))
(out / 'empty-pass-copy-v4-build.wrapper.rc').write_text(str(rc) + '\n')
if rc == 0:
    with (stage / 'qualify.stdout').open('x') as stdout, (stage / 'qualify.stderr').open('x') as stderr:
        child = subprocess.Popen(['python3', str(qualifier), 'private'], cwd=private,
                                 env=env, stdout=stdout, stderr=stderr)
        write('QUALIFIER_STARTED.json', dict(pid=child.pid, parent_pid=os.getpid(), utc=utc()))
        rc = child.wait()
    write('QUALIFIER_EXIT.json', dict(pid=child.pid, exit_code=rc, utc=utc(), stage_sha256=stage_sha))
write('ROOT_PARENT_COMPLETE.json', dict(pid=os.getpid(), exit_code=rc, utc=utc(), stage_sha256=stage_sha))
raise SystemExit(rc if rc >= 0 else 1)
