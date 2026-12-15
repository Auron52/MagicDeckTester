"""Audit active Coin PGO ownership, forward pins, timers and viewer without engine work."""
import datetime, hashlib, json, subprocess, urllib.request
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
RB = ROOT / 'build/scratch/claude-triple-fold/rb'
OUT = ROOT / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215'
r = json.loads((OUT / 'receipt.json').read_text())
registration = json.loads((OUT / 'owner-registration.json').read_text())
now = datetime.datetime.now(datetime.timezone.utc)

def identity(pid, start):
    fields = Path(f'/proc/{pid}/stat').read_text().split(') ', 1)[1].split()
    assert fields[0] != 'Z' and fields[19] == str(start), (pid, start)

for key, expected in r['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + key], cwd=ROOT, text=True).strip() == expected
for path, expected in r['pins'].items():
    assert hashlib.sha256(Path(path).read_bytes()).hexdigest() == expected, path
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts', 'references'], cwd=ROOT, text=True).strip()
identity(4019788, 67159635)
identity(4095203, 68170506)
identity(110960, 70658088)
if r['stage'] == 'RUNNING_OFFICIAL_PGO':
    identity(registration['driver_pid'], registration['driver_starttime'])
    identity(r['child_pid'], r['child_starttime'])
    assert (now - datetime.datetime.fromisoformat(r['last_observed'])).total_seconds() < 15
heartbeats = {}
for name in ('observer-poll-20261214-1705-heartbeat.json', 'standby-return-observer-20261215-0547-heartbeat.json'):
    heartbeat = json.loads((RB / name).read_text())
    stamp = heartbeat.get('observed') or heartbeat.get('utc') or heartbeat.get('observed_at')
    assert stamp, heartbeat
    assert (now - datetime.datetime.fromisoformat(stamp)).total_seconds() < 90, heartbeat
    heartbeats[name] = heartbeat
with urllib.request.urlopen('http://127.0.0.1:8081', timeout=10) as response:
    assert response.status == 200
audit = {'observed': now.isoformat(), 'owner': '/root', 'stage': r['stage'],
         'phase': r.get('phase'), 'trees': r['trees'], 'pins_and_protected_files_exact': True,
         'viewer_http': 200, 'timer_heartbeats': heartbeats, 'backup': '/root/continuity_backup',
         'goal': 'ACTIVE', 'closed_host_wakeup_verified': False}
with (RB / 'codex-root-ownership-checks.jsonl').open('a') as output:
    output.write(json.dumps(audit) + '\n')
print(json.dumps(audit))
