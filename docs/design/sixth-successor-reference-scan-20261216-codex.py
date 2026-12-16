"""Persist the reference safety scanner's actual output and wait status across handoffs."""
import datetime, json, os, subprocess
from pathlib import Path
P=Path('/workspaces/MagicDeckTester')
O=P/'build/scratch/claude-orchard/current-recovery-20261216/sixth-successor-reference-scan'
O.mkdir(exist_ok=False)
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
r=dict(owner='continuity_backup/replacement_standby',driver_pid=os.getpid(),started=now(),
       command=['python3','scripts/check_references_safe.py'],cwd=str(P),stage='PREPARED')
def save():
 t=O/'receipt.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
save()
with (O/'stdout').open('w') as out,(O/'stderr').open('w') as err:
 c=subprocess.Popen(r['command'],cwd=P,stdin=subprocess.DEVNULL,stdout=out,stderr=err)
 r.update(stage='RUNNING',child_pid=c.pid,child_start=Path('/proc/'+str(c.pid)+'/stat').read_text().split(') ',1)[1].split()[19]);save()
 r.update(returncode=c.wait(),finished=now(),stage='TERMINAL');save()
