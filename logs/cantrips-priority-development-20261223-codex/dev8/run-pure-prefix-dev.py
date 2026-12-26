import hashlib,json,os,subprocess
from pathlib import Path
s=Path('/workspaces/MagicDeckTester/build/runs/cantrips-pure-prefix-dev-20261223-codex')
t=json.loads((s/'STAGED.json').read_text())
for rel,h in t['pins'].items():assert hashlib.sha256((s/rel).read_bytes()).hexdigest()==h,rel
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','DOCTEST_'))};env.update(t['env'])
with (s/'batch.stdout').open('w') as stdout,(s/'batch.stderr').open('w') as stderr:
 rc=subprocess.run(t['argv'],cwd=s,env=env,stdout=stdout,stderr=stderr).returncode
(s/'batch.rc').write_text(str(rc)+'\n')
raise SystemExit(rc)
