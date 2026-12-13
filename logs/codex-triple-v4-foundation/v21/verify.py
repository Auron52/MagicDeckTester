import json,hashlib,sys
from pathlib import Path
w=Path('/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex');d=Path(__file__).parent
f=json.loads((d/'frozen.json').read_text());bad=[p for p,h in f['files'].items() if not (w/p).is_file() or hashlib.sha256((w/p).read_bytes()).hexdigest()!=h]
print(json.dumps({'paths':len(f['files']),'changed':bad}));sys.exit(bool(bad))
