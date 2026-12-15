"""Read-only bounded progress from the canonical CMC leaf queue and owner timers."""
import json, time
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
RB = ROOT / 'build/scratch/claude-triple-fold/rb'
QUEUE = ROOT / 'logs/vlq_cmc_burn'

def read(path):
    for attempt in range(10):
        try: return json.loads(path.read_text())
        except json.JSONDecodeError:
            if attempt == 9: raise
            time.sleep(.01)

def tail(path):
    if not path.exists(): return None
    with path.open('rb') as stream:
        stream.seek(max(0, path.stat().st_size - 32768))
        lines = stream.read().decode(errors='replace').splitlines()
    return lines[-1] if lines else None

r = read(ROOT / 'logs/CMC_Burn_valueleaf/r1-current-source-20261215/receipt.json')
a = read(RB / 'observer-poll-20261214-1705-heartbeat.json')
b = read(RB / 'standby-direct-observer-20261214-1745-heartbeat.json')
print(json.dumps({'observed': r.get('last_observed'), 'stage': r['stage'],
                  'memoryGB': round(r.get('committed_bytes', 0) / 1e9, 2),
                  'peakGB': round(r.get('peak_committed_bytes', 0) / 1e9, 2),
                  'ramGB': round(r.get('host_available_bytes', 0) / 1e9, 2),
                  'diskGB': round(r.get('host_disk_free_bytes', 0) / 1e9, 2),
                  'guard': r.get('guard_fired'), 'tail': tail(QUEUE / 'driver.log'),
                  'completed_markers': sorted(p.name for p in (QUEUE / 'done').glob('*') if p.is_file()),
                  'rows_tail': tail(QUEUE / 'rows.batch.log'),
                  'matrix_tail': tail(QUEUE / 'matrix.log'),
                  'timers': [a['last_fire'], b['last_fire']]}))
