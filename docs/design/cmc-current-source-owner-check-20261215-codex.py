"""Read-only ownership/progress audit for the landed CMC current-source PGO."""
import datetime, hashlib, json, subprocess, time, urllib.request
from pathlib import Path
ROOT = Path('/workspaces/MagicDeckTester')
RB = ROOT / 'build/scratch/claude-triple-fold/rb'

def read(path):
    for attempt in range(10):
        try: return json.loads(path.read_text())
        except json.JSONDecodeError:
            if attempt == 9: raise
            time.sleep(.01)

r = read(ROOT / 'logs/CMC_Burn_mullgen/r5-current-source-pgo-20261215/receipt.json')
terminal = r['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO'
assert r['stage'] == 'RUNNING_OFFICIAL_PGO' or terminal
assert not r.get('guard_fired')
processes = {}
for pid, start in {4019788: '67159635', 4095203: '68170506', 110960: '70658088',
                   396549: '75843272', 396632: '75843694'}.items():
    path = Path(f'/proc/{pid}/stat')
    stat = path.read_text().split(') ', 1)[1].split() if path.exists() else None
    retired = (terminal and pid in (396549, 396632)) or (pid == 396632 and r.get('returncode') == 0)
    if retired:
        assert stat is None or stat[19] != start or stat[0] == 'Z'
        processes[str(pid)] = {'expected_retired': True, 'starttime': start}
    else:
        assert stat and stat[19] == start and stat[0] != 'Z'
        processes[str(pid)] = {'live': True, 'starttime': start}
now = datetime.datetime.now(datetime.timezone.utc)
a = read(RB / 'observer-poll-20261214-1705-heartbeat.json')
b = read(RB / 'standby-direct-observer-20261214-1745-heartbeat.json')
assert (now - datetime.datetime.fromisoformat(a['observed'])).total_seconds() < 60
assert (now - datetime.datetime.fromisoformat(b['observed_at'])).total_seconds() < 60
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()
assert not git('status', '--porcelain', '--', 'src', 'scripts', 'test', 'decks/CMC Burn', 'decks/Donate', 'references')
assert {k: git('rev-parse', 'HEAD:' + k) for k in r['trees']} == r['trees']
protected = read(RB / 'cmc-primary-protected-before-landing-20261215.json')
assert all(hashlib.sha256((ROOT / p).read_bytes()).hexdigest() == h for p, h in protected.items())
record = {'checked': now.isoformat(), 'owner': '/root', 'goal': 'separate tool check required',
          'processes': processes, 'root_timer_fire': a['last_fire'], 'standby_timer_fire': b['last_fire'],
          'primary_trees': r['trees'], 'shared_landed': 'b2e001f1354933cb7190f0ee1df15e1324f39848',
          'protected_files_exact': True, 'primary_references_clean': True,
          'viewer_http': urllib.request.urlopen('http://localhost:8081', timeout=5).status,
          'stage': r['stage'], 'memory_bytes': r.get('committed_bytes'),
          'peak_bytes': r['peak_committed_bytes'], 'host_available_bytes': r.get('host_available_bytes'),
          'host_disk_free_bytes': r.get('host_disk_free_bytes'), 'completion_cell': 1423,
          'exec_session': 10733, 'closed_host_wake_guarantee': False}
with (RB / 'codex-root-ownership-checks.jsonl').open('a') as out: out.write(json.dumps(record) + '\n')
print(json.dumps({k: v for k, v in record.items() if k != 'processes'}, indent=2))
