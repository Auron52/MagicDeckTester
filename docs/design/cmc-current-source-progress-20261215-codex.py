"""Read-only PGO/continuity status; no engine execution or files changed."""
import json, time
from pathlib import Path
ROOT = Path('/workspaces/MagicDeckTester')
RB = ROOT / 'build/scratch/claude-triple-fold/rb'

def read(path):
    for attempt in range(10):
        try: return json.loads(path.read_text())
        except json.JSONDecodeError:
            if attempt == 9: raise
            time.sleep(.01)

directory = ROOT / 'logs/CMC_Burn_mullgen/r5-current-source-pgo-20261215'
r = read(directory / 'receipt.json')
a = read(RB / 'observer-poll-20261214-1705-heartbeat.json')
b = read(RB / 'standby-direct-observer-20261214-1745-heartbeat.json')
lines = (directory / 'build.log').read_text().splitlines()
stages = [line for line in lines if line.startswith('>>> pgo ')]
substage = stages[-1] if stages else ''
training_tail = None
if 'pgo 2/3:' in substage:
    path = ROOT / 'build/pgo-work/train.log'
    train_lines = path.read_text().splitlines() if path.exists() else []
    training_tail = train_lines[-1] if train_lines else None
print(json.dumps({'observed': r.get('last_observed'), 'stage': r['stage'],
                  'memoryGB': round(r.get('committed_bytes', 0) / 1e9, 2),
                  'peakGB': round(r.get('peak_committed_bytes', 0) / 1e9, 2),
                  'ramGB': round(r.get('host_available_bytes', 0) / 1e9, 2),
                  'diskGB': round(r.get('host_disk_free_bytes', 0) / 1e9, 2),
                  'guard': r.get('guard_fired'), 'substage': substage,
                  'tail': lines[-1] if lines else '', 'training_tail': training_tail,
                  'timers': [a['last_fire'], b['last_fire']]}))
