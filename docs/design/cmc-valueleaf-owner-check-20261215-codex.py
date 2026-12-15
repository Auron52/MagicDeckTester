"""Read-only process/freeze audit; appends its own evidence, never launches a game."""
import datetime, hashlib, json, subprocess, sys, time, urllib.request
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
RB = ROOT / 'build/scratch/claude-triple-fold/rb'
OUT = ROOT / 'logs/CMC_Burn_valueleaf' / (sys.argv[1] if len(sys.argv) > 1 else 'r1-current-source-20261215')

def read(path):
    for attempt in range(10):
        try: return json.loads(path.read_text())
        except json.JSONDecodeError:
            if attempt == 9: raise
            time.sleep(.01)

r = read(OUT / 'receipt.json')
registration = read(OUT / 'owner-registration.json')
terminal = r['stage'] == 'CANONICAL_VALUELEAF_RETURNED_ZERO_REQUIRES_REVIEW'
assert r['stage'] == 'RUNNING_CANONICAL_VALUELEAF' or terminal
assert not r.get('guard_fired')
processes = {4019788: '67159635', 4095203: '68170506', 110960: '70658088',
             r['pid']: registration['driver_starttime'], r['child_pid']: r['child_starttime']}
for pid, start in processes.items():
    path = Path(f'/proc/{pid}/stat')
    stat = path.read_text().split(') ', 1)[1].split() if path.exists() else None
    retired = (terminal and pid in (r['pid'], r['child_pid'])) or (pid == r['child_pid'] and r.get('returncode') == 0)
    if retired: assert stat is None or stat[19] != start or stat[0] == 'Z'
    else: assert stat and stat[19] == start and stat[0] != 'Z'
now = datetime.datetime.now(datetime.timezone.utc)
a = read(RB / 'observer-poll-20261214-1705-heartbeat.json')
b = read(RB / 'standby-direct-observer-20261214-1745-heartbeat.json')
assert (now - datetime.datetime.fromisoformat(a['observed'])).total_seconds() < 60
assert (now - datetime.datetime.fromisoformat(b['observed_at'])).total_seconds() < 60
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()
assert not git('status', '--porcelain', '--', 'src', 'scripts', 'test', 'references')
assert {k: git('rev-parse', 'HEAD:' + k) for k in r['trees']} == r['trees']
assert all(hashlib.sha256(Path(p).read_bytes()).hexdigest() == h for p, h in r['pins'].items())
protected = read(RB / 'cmc-primary-protected-before-landing-20261215.json')
assert all(hashlib.sha256((ROOT / p).read_bytes()).hexdigest() == h for p, h in protected.items())
record = {'checked': now.isoformat(), 'owner': '/root', 'goal': 'separate tool check required',
          'root_timer_fire': a['last_fire'], 'standby_timer_fire': b['last_fire'],
          'primary_trees': r['trees'], 'protected_files_exact': True,
          'primary_references_clean': True, 'frozen_inputs_exact': True,
          'viewer_http': urllib.request.urlopen('http://localhost:8081', timeout=5).status,
          'stage': r['stage'], 'driver_pid': r['pid'], 'child_pid': r['child_pid'],
          'memory_bytes': r.get('committed_bytes'), 'peak_bytes': r['peak_committed_bytes'],
          'completion_cell': registration['completion_cell'], 'exec_session': registration['exec_session'],
          'closed_host_wake_guarantee': False}
with (RB / 'codex-root-ownership-checks.jsonl').open('a') as out: out.write(json.dumps(record) + '\n')
print(json.dumps(record, indent=2))
