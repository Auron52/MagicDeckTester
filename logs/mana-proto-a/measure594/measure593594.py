from pathlib import Path
import datetime,hashlib,json,os,re,shutil,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');os.chdir(root)
expected='73a7c1822fe67320d053ff2d886ca48af1bd9c1a'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==expected
assert not subprocess.check_output(['git','status','--porcelain','--untracked-files=no','--','src'],text=True).strip()
assert (root/'build/PGO/SRC_TREE').read_text().strip()==expected
train=(root/'build/pgo-work/train.log').read_text();trained=re.findall(r'(?m)^(.+): played=(\d+) ',train)
assert len(trained)==360 and sum(int(n) for _,n in trained)==9526
binary=s/'mtg-i83-pgo';assert not binary.exists();shutil.copy2(root/'build/PGO/mtg',binary)
workers=len(os.sched_getaffinity(0))
meta=dict(status='RUNNING',source_commit='c7d647c2eb88c8bee810a5701f7d49d3621c5a5f',source_tree=expected,workers=workers,rss_cap_gb=28,training_jobs=360,training_games=9526,binary=str(binary),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
def save(): (s/'measure593594.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
env.pop('MTG_FLUCT_HOLLOW_FIRST',None)
rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
def rows(p):return {m[1]:m.groups()[1:5] for m in rx.finditer(p.read_text())}
def run(label,manifest,boardcheck):
 e=dict(env)
 if boardcheck:e['MTG_RESOURCE_BOARD_CHECK']='1'
 else:e['MTG_RESOURCE_BOARD_CHECK']='0'
 with (s/(label+'.out')).open('w') as out,(s/(label+'.err')).open('w') as err:r=subprocess.run([str(binary),'--batch',str(manifest),'--threads',str(workers),'--game-log-dir',str(s/(label+'-wins'))],stdout=out,stderr=err,env=e)
 meta[label+'_engine_exit']=r.returncode;save();assert r.returncode==0,(label,r.returncode)
 assert not re.search(r'(BOARD|ENABLER)-CHECK MISMATCH',(s/(label+'.err')).read_text()),label
 print(label+' OWNexit0',flush=True)
run('parity593',s/'parity593.json',True)
a={**rows(s/'control589.out'),**rows(s/'screen589.out')};b=rows(s/'parity593.out');assert a==b and len(b)==136 and sum(int(v[0]) for v in b.values())==652
for suffix in ['wins','units']:
 old={f.name:f.read_bytes() for label in ['control589','screen589'] for f in (s/(label+'-wins')).glob('*.'+suffix)}
 new={f.name:f.read_bytes() for f in (s/'parity593-wins').glob('*.'+suffix)}
 assert old==new and len(new)==136,suffix
fd=lambda p:sorted(line for line in p.read_text().splitlines() if '[fd-diverge]' in line)
assert fd(s/'parity593.err')==sorted(fd(s/'control589.err')+fd(s/'screen589.err'))
meta['parity593']=dict(status='COMPLETE',jobs=136,games=652,all_outcomes_work_exact_Release=True,known_fd_observations=2);save()
# This block is fresh relative to the 1171 development block; both formats use explicit heads.
jobs=json.loads((s/'fluct573.json').read_text())['jobs'];assert len(jobs)==8 and sum(j['games'] for j in jobs)==8000
assert all(j['seed']==1172000 and j['game_index']==1172000 and j['games']==1000 for j in jobs)
assert all((j['starting_life'],j['opponent_heads'])==((30,2) if j['name'].endswith('-2hg') else (20,1)) for j in jobs)
artifacts=list((root/'decks/Fluctuator').iterdir())+[root/'src/cards/data/cards.json',root/'src/ai/data/heuristic_defaults.env']
meta['fluct594_artifacts']={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in artifacts if p.is_file()};save()
run('fluct594',s/'fluct573.json',False)
r=rows(s/'fluct594.out');assert len(r)==8 and sum(int(v[0]) for v in r.values())==8000
stats={}
for line in (s/'fluct594.err').read_text().splitlines():
 if not line.startswith('[mana-play] '):continue
 fields=dict(re.findall(r'(\w+)=(\S+)',line));stats[(fields['job'],int(fields['ggi']))]=fields
assert len(stats)==8000
score=lambda w:w if w>0 else 9
result={}
for fmt in ['standard','2hg']:
 for arm in ['off','A']:
  names=[f'fluct573-{arm}-{flag}-{fmt}' for flag in [0,1]]
  def wins(n):return {int(a[0]):(int(a[1]),a[2]) for line in (s/'fluct594-wins'/(n+'.wins')).read_text().splitlines() if len(a:=line.split())==3}
  old,new=map(wins,names);assert set(old)==set(new)==set(range(1172000,1173000))
  counts=dict(earlier=0,recovered=0,later=0,lost=0);changes=[]
  for gi,o in old.items():
   n=new[gi]
   if o[0]==n[0]:continue
   kind='recovered' if o[0]<=0<n[0] else 'lost' if n[0]<=0<o[0] else 'earlier' if n[0]<o[0] else 'later';counts[kind]+=1
   changes.append(dict(gi=gi,seed=gi,kind=kind,off_wt=o[0],on_wt=n[0],off_fp=o[1],on_fp=n[1]))
  cpu=[sum(int(stats[(name,gi)]['game_ns']) for gi in old)/1e9 for name in names]
  result[fmt+'-'+arm]=dict(jobs=names,games=1000,off_mean=sum(score(v[0]) for v in old.values())/1000,on_mean=sum(score(v[0]) for v in new.values())/1000,off_cpu_s=cpu[0],on_cpu_s=cpu[1],cpu_ratio=cpu[1]/cpu[0],off_units=int(r[names[0]][3]),on_units=int(r[names[1]][3]),counts=counts,changes=changes)
for path,sha in meta['fluct594_artifacts'].items():assert hashlib.sha256((root/path).read_bytes()).hexdigest()==sha,path
meta.update(status='COMPLETE',fluct594=result,fluct594_fd_observations=fd(s/'fluct594.err'),adoption=False,interpretation='One pooled PGO measurement; larger than the reused100 development screen. Every later/lost game remains open for actuald8/b0. Source/whole69 quality adoption is separate.')
save();print(json.dumps(dict(status=meta['status'],parity=meta['parity593'],fluct594=result),indent=2),flush=True)
