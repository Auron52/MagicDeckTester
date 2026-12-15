"""Read-only canonical attribution progress and actual continuity timer fires."""
import json
from pathlib import Path
import re
import time
root=Path('/workspaces/MagicDeckTester')
native=root/'.claude/worktrees/coin-viewer-controls-codex'
base=native/'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214/table-attribution-forward'
scratch=root/'build/scratch/cmc-adoption-attribution-r5-20261215'

def read(p):
    for a in range(10):
        try:return json.loads(p.read_text())
        except json.JSONDecodeError:
            if a==9:raise
            time.sleep(.01)
r=read(base/'receipt.json')
progress={}
for deck in ('cmcburn','cmcburn2hg'):
    progress[deck]={}
    for arm in ('off','on'):
        p=scratch/deck/f'{arm}.log'
        if not p.exists():continue
        lines=p.read_text().splitlines()
        done={m[1]:int(m[2]) for s in lines if (m:=re.match(r'^(\S+): played=(\d+)',s))}
        progress[deck][arm]={'complete_jobs':len(done),'complete_games':sum(done.values()),'tail':next((s[:200] for s in reversed(lines) if s.strip()),'')}
rb=root/'build/scratch/claude-triple-fold/rb'
timers=[read(rb/'observer-poll-20261214-1705-heartbeat.json')['last_fire'],read(rb/'standby-direct-observer-20261214-1745-heartbeat.json')['last_fire']]
print(json.dumps({'stage':r['stage'],'deck':r.get('deck'),'observed':r.get('last_observed'),
                  'memoryGB':round(r.get('committed_bytes',0)/1e9,2),'ramGB':round(r.get('host_available_bytes',0)/1e9,2),
                  'diskGB':round(r.get('host_disk_free_bytes',0)/1e9,2),'guard':r.get('guard_fired'),'progress':progress,'timers':timers}))
