from pathlib import Path
import datetime,hashlib,json,os,subprocess
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');out=s/'conv597';binary=s/'mtg-i83-pgo'
os.chdir(root)
p=json.loads((s/'measure593594.json').read_text());assert p['parity593']['status']=='COMPLETE'
expected='73a7c1822fe67320d053ff2d886ca48af1bd9c1a'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==expected
assert (root/'build/PGO/SRC_TREE').read_text().strip()==expected
assert not subprocess.check_output(['git','status','--porcelain','--untracked-files=no','--','src'],text=True).strip()
assert hashlib.sha256(binary.read_bytes()).hexdigest()==p['binary_sha256']
assert not (out/'run.out').exists()
assert (out/'manifest.json').read_bytes()==(s/'conv475/manifest.json').read_bytes()
workers=len(os.sched_getaffinity(0))
meta={'status':'RUNNING','source':'c7d647c2eb88c8bee810a5701f7d49d3621c5a5f','source_tree':expected,'input':'Exact conv475/387/31 66decks140jobs1126games; heavy AA/EDF/Galadriel remain separately open.','resource_board_check':True,'oracle':2,'workers':workers,'rss_cap_gb':28,'binary':str(binary),'binary_sha256':p['binary_sha256'],'compiler_parity':'parity593 COMPLETE, ownexit0, all136/652 exact Release physical/work','started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat()}
(out/'scope.json').write_text(json.dumps(meta,indent=2)+'\n')
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_RESOURCE_BOARD_CHECK='1')
r=subprocess.run(['python3',str(s/'conv.py'),'run','conv597','--bin',str(binary),'--threads',str(workers)],env=env)
meta['driver_own_exit']=r.returncode;(out/'scope.json').write_text(json.dumps(meta,indent=2)+'\n')
assert r.returncode==0
assert (out/'DONE').read_text().strip()=='rc=0'
subprocess.run(['python3',str(s/'analyze597.py')],check=True)
