from pathlib import Path
import datetime, hashlib, json, os, re, shutil, subprocess, sys

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
if (s/'stop626.json').exists():
    reason=json.loads((s/'stop626.json').read_text())
    (s/'verify626.json').write_text(json.dumps(dict(status='STOPPED_BEFORE_ENGINE',engine_run=False,disposition=reason),indent=2)+'\n')
    print('626 intentional preflight stop: '+reason['reason'],flush=True)
    sys.exit(75)
prior=json.loads((s/'walk609.json').read_text())['jobs']
jobs=[];paired={}
for j in prior:
    jobs.append(j)
    if j.get('flags',{}).get('MTG_MANA_SOLVER_AUGMENT',False):
        n=json.loads(json.dumps(j));n['name']='nonbind626-on-'+j['name'];n['flags']['MTG_AUGMENT_NONBINDING_BOUND']=True
        jobs.append(n);paired[n['name']]=j['name']
manifest=s/'nonbind626.json';manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
binary=s/'mtg-i88-nonbinding';assert not binary.exists();shutil.copy2(root/'build/Release/mtg',binary)
files=['src/ai/TurnSolver.cpp','src/ai/HeuristicArm.h']
meta=dict(status='RUNNING',base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),source_hashes={p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in files},binary=str(binary),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),compiler='Release',workers=2,small_lane_slots=2,rss_cap_gb=8,jobs=len(jobs),games=sum(j['games'] for j in jobs),default='OFF',unit_status='Not run on this source: build625 targets engines only. Full unit rebuild remains owed.',purpose='Development equivalence gate and physical model-build counts, no CPU comparison beside the ongoing PGO pool.')
(s/'verify626.patch').write_bytes(subprocess.check_output(['git','diff','--',*files]))
def save():(s/'verify626.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
env=dict(os.environ,MTG_RESOURCE_BOARD_CHECK='1',MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
for k in ['MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_FLUCT_HOLLOW_FIRST']:env.pop(k,None)
try:
    with (s/'nonbind626.out').open('w') as out,(s/'nonbind626.err').open('w') as err:
        r=subprocess.run(['bash','scripts/box_lane.sh','--slots','2','--cap-gb','4','--',str(binary),'--batch',str(manifest),'--threads','2','--game-log-dir',str(s/'nonbind626-wins')],stdout=out,stderr=err,env=env)
    meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
    rx=re.compile(r'(?m)^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)')
    def rows(label):return {m[1]:(int(m[2]),m[3],m[4],int(m[6])) for m in rx.finditer((s/(label+'.out')).read_text())}
    old,new=rows('walk609'),rows('nonbind626')
    assert set(new)=={j['name'] for j in jobs} and sum(v[0] for v in new.values())==meta['games']
    meta['default_control_changes']=[dict(job=n,old=v,new=new[n]) for n,v in old.items() if v!=new[n]]
    meta['on_off_changes']=[dict(on=n,off=p,old=new[p],new=new[n]) for n,p in paired.items() if new[n]!=new[p]]
    meta['file_changes']=[]
    for suffix in ['wins','units']:
        for n in old:
            if (s/'walk609-wins'/(n+'.'+suffix)).read_bytes()!=(s/'nonbind626-wins'/(n+'.'+suffix)).read_bytes():meta['file_changes'].append(dict(kind='default',job=n,suffix=suffix))
        for n,p in paired.items():
            if (s/'nonbind626-wins'/(n+'.'+suffix)).read_bytes()!=(s/'nonbind626-wins'/(p+'.'+suffix)).read_bytes():meta['file_changes'].append(dict(kind='on_off',job=n,suffix=suffix))
    raw=(s/'nonbind626.err').read_text();stats={}
    for line in raw.splitlines():
        if line.startswith('[mana-play] '):
            f=dict(re.findall(r'(\w+)=(\S+)',line));stats[(f['job'],int(f['ggi']))]=f
    physical=[]
    for (n,gi),v in stats.items():
        if n not in paired:continue
        o=stats[(paired[n],gi)]
        physical.append(dict(on=n,off=paired[n],gi=gi,old_pf=[int(x) for x in o['pf'].split('/')],new_pf=[int(x) for x in v['pf'].split('/')],old_wt=int(o['wt']),new_wt=int(v['wt']),old_fp=o['fp'],new_fp=v['fp']))
    meta['physical_comparisons']=physical
    meta['physical_totals']={arm:[sum(v[arm+'_pf'][i] for v in physical) for i in range(4)] for arm in ['old','new']}
    meta['model_build_work_removed']=any(meta['physical_totals']['new'][i]<meta['physical_totals']['old'][i] for i in [2,3])
    meta['board_mismatches']=raw.count('BOARD-CHECK MISMATCH');meta['enabler_mismatches']=raw.count('ENABLER-CHECK MISMATCH')
    meta['fd_observations']=[dict(re.findall(r'(\w+)=(\S+)',line)) for line in raw.splitlines() if '[fd-diverge]' in line]
    save()
    assert not meta['board_mismatches'] and not meta['enabler_mismatches']
    assert not meta['default_control_changes'] and not meta['on_off_changes'] and not meta['file_changes'],'equivalence changed'
    assert all(v['old_wt']==v['new_wt'] and v['old_fp']==v['new_fp'] for v in physical),'final state changed'
    for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
    meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
    print(json.dumps({k:v for k,v in meta.items() if k not in ['physical_comparisons','fd_observations']},indent=2),flush=True)
    # A legitimate negative experiment stops the dependent expensive gates.
    # The completion watcher reports75; metadata still records exact equivalence.
    if not meta['model_build_work_removed']:
        meta['disposition']='No model-build work removed; stop unit/timing follow-up and review discarding the trial.';save();sys.exit(75)
except BaseException as e:
    if isinstance(e,SystemExit) and e.code==75 and meta['status']=='COMPLETE':raise
    meta.update(status='FAILED',error=repr(e));save();raise
