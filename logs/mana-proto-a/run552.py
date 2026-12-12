from pathlib import Path
import datetime,hashlib,json,os,subprocess
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');out=s/'conv552';binary=s/'mtg-i79-pgo'
os.chdir(root)
p=json.loads((s/'parity551.json').read_text());assert p['status']=='COMPLETE'
expected='5936c66c0ddf730b11edd2a910ecb000d9b617eb'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==expected
assert (root/'build/PGO/SRC_TREE').read_text().strip()==expected
assert not subprocess.check_output(['git','status','--porcelain','--untracked-files=no','--','src'],text=True).strip()
assert hashlib.sha256(binary.read_bytes()).hexdigest()==p['sha256']
assert not (out/'run.out').exists()
assert (out/'manifest.json').read_bytes()==(s/'conv475/manifest.json').read_bytes()
workers=len(os.sched_getaffinity(0))
meta={'status':'RUNNING','source':'47c0a95db7f3a3b41271d0a85d911b108c97d0b7','source_tree':expected,'input':'Exact conv475/387/31 66decks140jobs1126games; heavy AA/EDF/Galadriel remain separately open.','oracle':2,'workers':workers,'rss_cap_gb':28,'binary':str(binary),'binary_sha256':p['sha256'],'compiler_parity':'parity551 COMPLETE, ownexit0, all68/188 exact Release physical/work','started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(out/'scope.json').write_text(json.dumps(meta,indent=2)+'\n')
env=dict(os.environ,MTG_RSS_CAP_GB='28')
r=subprocess.run(['python3',str(s/'conv.py'),'run','conv552','--bin',str(binary),'--threads',str(workers)],env=env)
meta['driver_own_exit']=r.returncode;(out/'scope.json').write_text(json.dumps(meta,indent=2)+'\n')
assert r.returncode==0
assert (out/'DONE').read_text().strip()=='rc=0'
subprocess.run(['python3',str(s/'analyze552.py')],check=True)
