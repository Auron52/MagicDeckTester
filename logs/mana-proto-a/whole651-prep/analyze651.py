from pathlib import Path
import collections,datetime,gzip,hashlib,json,re,subprocess,sys
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');d=s/'whole651'
sys.path.insert(0,str(root/'scripts'));import mana_inplay as mi
meta=json.loads((d/'meta.json').read_text());assert meta['engine_own_exit']==0 and meta['status'] in ['ENGINE_COMPLETE','ANALYZING','COMPLETE']
def save():
 p=d/'meta.tmp';p.write_text(json.dumps(meta,indent=2)+'\n');p.replace(d/'meta.json')
meta.update(status='ANALYZING',analysis_started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
try:
 jobs=json.loads((d/'manifest.json').read_text())['jobs'];stats,rows=mi.read_results(str(d))
 assert len(rows)==17700 and len(stats)==177000 and all(mi.complete_job(j,stats,rows) for j in jobs)
 assert all(j['max_turns']==8 for j in jobs)
 info={g['name']:g for g in meta['groups']};groups=collections.defaultdict(lambda:collections.defaultdict(dict));refcache={};controls=[]
 def wins(path):return {int(a[0]):(int(a[1]),a[2]) for l in path.read_text().splitlines() if len(a:=l.split())==3}
 def units(path):return {int(a[0]):int(a[1]) for l in path.read_text().splitlines() if len(a:=l.split())==2}
 for j in jobs:
  name=j['name'];arm,rest=name.split('__',1);group=rest.rsplit('_c',1)[0];g=info[group]
  ws=wins(d/'wins'/(name+'.wins'));us=units(d/'wins'/(name+'.units'));expected=set(range(j['game_index'],j['game_index']+j['games']))
  assert set(ws)==set(us)==expected and sum(us.values())==int(rows[name]['units'])
  for gi,(wt,digest) in ws.items():
   f=stats[(name,gi)];assert int(f['wt'])==wt
   if arm=='trial':assert 'walk_price' in f and 'gate' in f and 'consider' in f
   assert gi not in groups[group][arm]
   groups[group][arm][gi]=dict(wt=wt,digest=digest,units=us[gi],fp=f['fp'],cpu_ns=int(f['game_ns']),price=[int(x) for x in f.get('walk_price','0/0/0').split('/')],paid=sum(int(f.get(k,'0/0').split('/')[1]) for k in ['gate','consider']))
   if g['reused'] and arm=='old':
    ref=g['reference_old_job']
    if ref not in refcache:
     p=Path(meta['historical_reference'])/'wins';refcache[ref]=(wins(p/(ref+'.wins')),units(p/(ref+'.units')))
    rw,ru=refcache[ref]
    if (wt,digest,us[gi])!=(rw[gi][0],rw[gi][1],ru[gi]):controls.append(dict(group=group,gi=gi,old_wt=rw[gi][0],new_wt=wt,old_digest=rw[gi][1],new_digest=digest,old_units=ru[gi],new_units=us[gi]))
 score=lambda w:w if w>0 else 9
 def compare(a,b):
  assert set(a)==set(b) and len(a)==1000
  c=dict(earlier=0,later=0,recovered=0,lost=0,same_turn_changed_final_fingerprint=0,same_turn_changed_play_digest=0);changed=[]
  for gi,o in a.items():
   n=b[gi]
   if o['wt']==n['wt']:
    c['same_turn_changed_final_fingerprint']+=o['fp']!=n['fp'];c['same_turn_changed_play_digest']+=o['digest']!=n['digest'];continue
   kind='recovered' if o['wt']<=0<n['wt'] else 'lost' if n['wt']<=0<o['wt'] else 'earlier' if n['wt']<o['wt'] else 'later'
   c[kind]+=1;changed.append(dict(gi=gi,kind=kind,old=o,new=n))
  dm,dse=mi.mean_se([score(b[gi]['wt'])-score(a[gi]['wt']) for gi in a])
  return dict(games=1000,paired_delta_mean=dm,paired_delta_se=dse,old_mean=sum(score(v['wt']) for v in a.values())/1000,new_mean=sum(score(v['wt']) for v in b.values())/1000,counts=c,changes=changed)
 result={}
 for name,arms in groups.items():
  assert set(arms)==set(info[name]['arms']) and all(len(g)==1000 for g in arms.values())
  r=dict(arms={a:dict(games=1000,wins=sum(v['wt']>0 for v in g.values()),mean=sum(score(v['wt']) for v in g.values())/1000,units=sum(v['units'] for v in g.values()),cpu_s=sum(v['cpu_ns'] for v in g.values())/1e9) for a,g in arms.items()},trial_vs_old=compare(arms['old'],arms['trial']))
  if 'old_hollow' in arms:r.update(old_hollow_vs_old=compare(arms['old'],arms['old_hollow']),trial_vs_old_hollow=compare(arms['old_hollow'],arms['trial']))
  result[name]=r
 fd=[]
 for line in (d/'batch.err').open():
  if '[fd-diverge]' in line:fd.append(dict(re.findall(r'(\w+)=(\S+)',line)))
 # Timing is computed within this one pool, never against an earlier compiler/run.
 wall=d/'wall';wall.mkdir(exist_ok=True)
 selections={'all':jobs,'main69':[j for j in jobs if j['name'].split('__',1)[1].rsplit('_c',1)[0] in {g['name'] for g in meta['groups'] if g['cohort']=='reused_standard'}]}
 selections.update({name:[j for j in jobs if j['name'].split('__',1)[1].rsplit('_c',1)[0]==name] for name in info})
 for name,js in selections.items():
  p=wall/(name+'.json');p.write_text(json.dumps(dict(same_seed_inflight=0,jobs=js),indent=2)+'\n')
  with (wall/(name+'.txt')).open('w') as out:subprocess.run(['python3',str(root/'scripts/ab_wall.py'),str(p),str(d/'batch.out'),'--base','old','--arms','trial,old_hollow'],stdout=out,check=True)
 # Give Fluctuator the same funded policy on both sides when attributing A itself.
 # This is a derived view of existing results, not another engine run.
 main_groups={g['name'] for g in meta['groups'] if g['cohort']=='reused_standard'}
 payer_jobs=[];aliases={}
 for j in jobs:
  arm,rest=j['name'].split('__',1);name=rest.rsplit('_c',1)[0]
  if name not in main_groups:continue
  base='old_hollow' if 'old_hollow' in info[name]['arms'] else 'old'
  if arm not in [base,'trial']:continue
  role='base' if arm==base else 'trial';copy=dict(j);copy['name']=role+'__'+rest
  aliases[j['name']]=copy['name'];payer_jobs.append(copy)
 assert len(payer_jobs)==13800 and len(set(aliases.values()))==13800
 pp=wall/'main69_fixed_policy.json';pp.write_text(json.dumps(dict(same_seed_inflight=0,jobs=payer_jobs,source_manifest='whole651/manifest.json',job_aliases=aliases,scope='A payer attribution: Fluctuator uses old_hollow baseline; every other deck uses old. Original raw results remain unchanged.'),indent=2)+'\n')
 selected=[]
 for line in (d/'batch.out').open():
  source,sep,tail=line.partition(':')
  if sep and source in aliases:selected.append(aliases[source]+sep+tail)
 assert len(selected)==len(payer_jobs)
 po=wall/'main69_fixed_policy.out';po.write_text(''.join(selected))
 with (wall/'main69_fixed_policy.txt').open('w') as out:subprocess.run(['python3',str(root/'scripts/ab_wall.py'),str(pp),str(po),'--base','base','--arms','trial'],stdout=out,check=True)
 fixed_counts=collections.Counter('better' if (r.get('trial_vs_old_hollow') or r['trial_vs_old'])['new_mean']<(r.get('trial_vs_old_hollow') or r['trial_vs_old'])['old_mean'] else 'worse' if (r.get('trial_vs_old_hollow') or r['trial_vs_old'])['new_mean']>(r.get('trial_vs_old_hollow') or r['trial_vs_old'])['old_mean'] else 'tie' for name,r in result.items() if name in main_groups)
 for name in info:
  if 'old_hollow' not in info[name]['arms']:continue
  with (wall/(name+'_fixed_policy.txt')).open('w') as out:subprocess.run(['python3',str(root/'scripts/ab_wall.py'),str(wall/(name+'.json')),str(d/'batch.out'),'--base','old_hollow','--arms','trial'],stdout=out,check=True)
 for f,h in meta['inputs'].items():assert hashlib.sha256((root/f).read_bytes()).hexdigest()==h,f
 counts=collections.Counter('better' if r['trial_vs_old']['new_mean']<r['trial_vs_old']['old_mean'] else 'worse' if r['trial_vs_old']['new_mean']>r['trial_vs_old']['old_mean'] else 'tie' for name,r in result.items() if info[name]['cohort']=='reused_standard')
 control_play_changes=sum((c['old_wt'],c['old_digest'])!=(c['new_wt'],c['new_digest']) for c in controls)
 out=dict(status='COMPLETE',source_commit=meta['source_commit'],source_tree=meta['source_tree'],binary_sha256=meta['binary_sha256'],workers=meta['workers'],groups=result,main69_mean_counts=dict(counts),main69_fixed_policy_mean_counts=dict(fixed_counts),historical_original_controls=dict(games=71000,changes=controls,all_exact=not controls,outcome_or_digest_changes=control_play_changes,work_only_changes=len(controls)-control_play_changes,outcomes_and_digests_exact=control_play_changes==0),forecast_execution_divergences=fd,notes='All later/lost outcomes remain explicit; unwon scores9 at maxturn8. Main69 uses reused seeds, fresh controls are separately labelled. Fluctuator trial includes funded Hollow-first, with an independent original-Hollow control. CPU comparisons use only the one matched PGO pool. No adoption/GT/ledger change.')
 (d/'result.json').write_text(json.dumps(out,indent=2)+'\n')
 (d/'all-games.json.gz').write_bytes(gzip.compress(json.dumps(groups,separators=(',',':')).encode(),mtime=0))
 meta.update(status='COMPLETE',analysis_completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),all_jobs_complete=True,historical_control_changes=len(controls),main69_mean_counts=dict(counts),main69_fixed_policy_mean_counts=dict(fixed_counts));save()
 print('whole651 COMPLETE177000; main69',dict(counts),'historical oldchanges',len(controls),'FD',len(fd),flush=True)
except BaseException as e:
 meta.update(status='FAILED_ANALYSIS',analysis_error=repr(e));save();raise
