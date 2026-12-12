from pathlib import Path
import hashlib,json,os,re,shutil,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
os.chdir(root)
expected='5936c66c0ddf730b11edd2a910ecb000d9b617eb'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==expected
assert not subprocess.check_output(['git','status','--porcelain','--untracked-files=no','--','src'],text=True).strip()
assert (root/'build/PGO/SRC_TREE').read_text().strip()==expected
src=root/'build/PGO/mtg';frozen=s8/'mtg-i79-pgo'
sha=hashlib.sha256(src.read_bytes()).hexdigest()
if frozen.exists(): assert hashlib.sha256(frozen.read_bytes()).hexdigest()==sha
else: shutil.copy2(src,frozen)
train=(root/'build/pgo-work/train.log').read_text()
played=re.findall(r'(?m)^(.+): played=(\d+) ',train)
assert len(played)==360 and sum(int(n) for _,n in played)==9526
meta={'status':'RUNNING','source_tree':expected,'binary':str(frozen),'sha256':sha,'training_jobs':360,'training_games':9526,'manifest':'rad546-new.json','baseline':'rad546-new Release','workers':os.sched_getaffinity(0).__len__()}
(s8/'parity551.json').write_text(json.dumps(meta,indent=2)+'\n')
env=dict(os.environ,MTG_PGO='0',MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
with (s8/'parity551.out').open('w') as out,(s8/'parity551.err').open('w') as err:
 r=subprocess.run([str(frozen),'--batch',str(s8/'rad546-new.json'),'--threads',str(len(os.sched_getaffinity(0))),'--game-log-dir',str(s8/'parity551-wins')],stdout=out,stderr=err,env=env)
meta['engine_exit']=r.returncode
assert r.returncode==0
rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
def rows(path):return {m[1]:list(m.groups()[1:5]) for m in rx.finditer(path.read_text())}
a=rows(s8/'rad546-new.out');b=rows(s8/'parity551.out')
assert a==b and len(b)==68 and sum(int(x[0]) for x in b.values())==188
for suffix in ['wins','units']:
 old={f.name:f.read_bytes() for f in (s8/'rad546-new-wins').glob('*.'+suffix)}
 new={f.name:f.read_bytes() for f in (s8/'parity551-wins').glob('*.'+suffix)}
 assert old==new and len(new)==68
assert '[fd-diverge]' not in (s8/'parity551.err').read_text()
meta.update(status='COMPLETE',jobs=68,games=188,all_means_digests_work_per_game_wins_units_exact=True)
(s8/'parity551.json').write_text(json.dumps(meta,indent=2)+'\n')
print(json.dumps(meta),flush=True)
