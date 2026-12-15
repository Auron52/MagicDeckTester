"""Read-only bounded progress from the canonical CMC leaf queue and owner timers."""
import json, sys, time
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

attempt = sys.argv[1] if len(sys.argv) > 1 else 'r1-current-source-20261215'
r = read(ROOT / 'logs/CMC_Burn_valueleaf' / attempt / 'receipt.json')
a = read(RB / 'observer-poll-20261214-1705-heartbeat.json')
b = read(RB / 'standby-return-observer-20261215-0547-heartbeat.json')
print(json.dumps({'observed': r.get('last_observed'), 'stage': r['stage'],
                  'memoryGB': round(r.get('committed_bytes', 0) / 1e9, 2),
                  'peakGB': round(r.get('peak_committed_bytes', 0) / 1e9, 2),
                  'ramGB': round(r.get('host_available_bytes', 0) / 1e9, 2),
                  'diskGB': round(r.get('host_disk_free_bytes', 0) / 1e9, 2),
                  'guard': r.get('guard_fired'), 'tail': tail(QUEUE / 'driver.log'),
                  'completed_markers': sorted(p.name for p in (QUEUE / 'done').glob('*') if p.is_file()),
                  'fingerprint_tail': tail(ROOT / 'test/logs/smoke/batch.log') if not (QUEUE / 'done/00_freeze').exists() else None,
                  'rows_tail': tail(QUEUE / 'rows.batch.log') if not (QUEUE / 'done/A_rows').exists() else None,
                  'matrix_tail': tail(QUEUE / 'matrix.log') if not (QUEUE / 'done/C_matrix').exists() else None,
                  'measure_tail': tail(QUEUE / 'measure.log') if not (QUEUE / 'done/E_measure').exists() else None,
                  'playset_tail': tail(QUEUE / 'playset/grid.log') if not (QUEUE / 'done/E7_playset').exists() else None,
                  'timers': [a['last_fire'], b['last_fire']]}))
