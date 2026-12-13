import json,hashlib,sys
from pathlib import Path
w=Path('/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex');d=Path(__file__).parent
f=json.loads((d/'frozen.json').read_text());bad=[]
for p,h in f['files'].items():
 if not (w/p).is_file() or hashlib.sha256((w/p).read_bytes()).hexdigest()!=h:bad.append(p)
for p,h in f['external'].items():
 if not Path(p).is_file() or hashlib.sha256(Path(p).read_bytes()).hexdigest()!=h:bad.append(p)
for p,h in f['scripts'].items():
 if not (d/p).is_file() or hashlib.sha256((d/p).read_bytes()).hexdigest()!=h:bad.append('script:'+p)
print(json.dumps({'paths':len(f['files']),'external_paths':len(f['external']),'changed':bad}));sys.exit(bool(bad))
