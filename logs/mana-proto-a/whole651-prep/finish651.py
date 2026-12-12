from pathlib import Path
import json,os,subprocess,time
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');p=s/'whole651/meta.json';initial=json.loads(p.read_text());pid=initial['driver_pid']
while True:
 try:os.kill(pid,0)
 except ProcessLookupError:break
 time.sleep(15)
d=json.loads(p.read_text())
if d['status']=='COMPLETE':raise SystemExit(0)
if d.get('engine_own_exit')!=0 or d['status']!='ENGINE_COMPLETE':
 print('finish651 skips analysis: engine/driver did not complete successfully; inspect metadata',flush=True);raise SystemExit(75)
rc=subprocess.run(['python3',str(s/'analyze651.py')],cwd='/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a').returncode
raise SystemExit(rc)
