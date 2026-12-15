"""Read-only R5 tier progress; no engine, launcher, GT acceptance or scheduler."""
import datetime
import json
from pathlib import Path
import re
import sys
import time

phase = sys.argv[1]
assert phase in ('baseline-off', 'table-on')
primary = Path('/workspaces/MagicDeckTester')
native = primary / '.claude/worktrees/coin-viewer-controls-codex'
base = native / 'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214' / phase

def read_json(path):
    for attempt in range(10):
        try:
            return json.loads(path.read_text())
        except json.JSONDecodeError:
            if attempt == 9:
                raise
            time.sleep(.01)

receipt = read_json(base / 'receipt.json')
started = datetime.datetime.fromisoformat(receipt['started']).timestamp()
directory = native / 'test/logs/combined'
manifest, batch = directory / 'manifest.json', directory / 'batch.log'
completed, jobs = {}, []
if manifest.exists() and batch.exists() and min(manifest.stat().st_mtime, batch.stat().st_mtime) >= started:
    jobs = read_json(manifest)['jobs']
    allowed = {job['name'] for job in jobs}
    for line in batch.read_text().splitlines():
        match = re.match(r'^(\S+): played=(\d+)\b', line)
        if match and match[1] in allowed:
            completed[match[1]] = int(match[2])
tail = (base / 'phase.log').read_text().splitlines() if (base / 'phase.log').exists() else []
root = read_json(primary / 'build/scratch/claude-triple-fold/rb/observer-poll-20261214-1705-heartbeat.json')
backup = read_json(primary / 'build/scratch/claude-triple-fold/rb/standby-direct-observer-20261214-1745-heartbeat.json')
print(json.dumps({'phase': phase, 'observed': receipt.get('last_observed'),
                  'stage': receipt['stage'], 'guard': receipt.get('guard_fired'),
                  'memoryGB': round(receipt.get('committed_bytes', 0) / 1e9, 2),
                  'ramGB': round(receipt.get('host_available_bytes', 0) / 1e9, 2),
                  'diskGB': round(receipt.get('host_disk_free_bytes', 0) / 1e9, 2),
                  'completed_jobs': len(completed), 'expected_jobs': len(jobs),
                  'completed_games': sum(completed.values()),
                  'expected_games': sum(job['games'] for job in jobs),
                  'pipeline_tail': next((line[:240] for line in reversed(tail) if line.strip()), ''),
                  'rootfire': root.get('last_fire'), 'backupfire': backup.get('last_fire')}))
