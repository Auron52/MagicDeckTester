from pathlib import Path
import datetime, hashlib, json, os, re, subprocess, sys

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');stage=s/'quality630';stage.mkdir(exist_ok=False)
sys.path.insert(0,str(root/'scripts'));import mana_inplay as mi
original=json.loads((s/'quality614.json').read_text());initial=json.loads((s/'quality614-meta.json').read_text())
assert initial['status']=='FAILED' and initial['engine_own_exit']==137
for ext in ['out','err']:(stage/('batch.0.'+ext)).symlink_to(s/('quality614.'+ext))
games,rows=mi.read_results(str(stage));pairs={}
for j in original['jobs']:pairs.setdefault(j['name'].split('__',1)[1],[]).append(j)
assert all(len(js)==3 for js in pairs.values()) and len(pairs)==600
retained=[p for p,js in pairs.items() if all(mi.complete_job(j,games,rows) for j in js)]
missing=set(pairs)-set(retained)
jobs=[j for j in original['jobs'] if j['name'].split('__',1)[1] in missing]
assert jobs
manifest=stage/'manifest.resume.json';manifest.write_text(json.dumps(dict(same_seed_inflight=0,jobs=jobs),indent=2)+'\n')
binary=Path(initial['binary']);assert hashlib.sha256(binary.read_bytes()).hexdigest()==initial['binary_sha256']
for p,h in initial['inputs'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
meta=dict(status='RUNNING',initial_scope=initial,workers=16,affinity=len(os.sched_getaffinity(0)),rss_cap_gb=28,reason='Actual32-worker attempt hit28GB RSSguard/exit137. Resume at16 on the same frozen binary; no restarted live process.',retained_pairs=retained,rerun_pairs=sorted(missing),retained_games=len(retained)*30,resume_jobs=len(jobs),resume_games=sum(j['games'] for j in jobs),total_scope_games=18000,started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),timing_scope='Each chunk triplet belongs to one attempt. Do not combine mixed32/16-worker CPU data into a single whole-cohort timing claim.')
def save():(stage/'meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();print(json.dumps({k:v for k,v in meta.items() if k not in ['initial_scope','retained_pairs','rerun_pairs']},indent=2),flush=True)
env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1',MTG_FD_ORACLE='1')
for k in ['MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_FLUCT_HOLLOW_FIRST','MTG_AUGMENT_NONBINDING_BOUND']:env.pop(k,None)
try:
    with (stage/'batch.out').open('w') as out,(stage/'batch.err').open('w') as err:
        r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock',str(binary),'--batch',str(manifest),'--threads','16','--game-log-dir',str(stage/'wins')],stdout=out,stderr=err,env=env)
    meta['engine_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
    combined,finished=mi.read_results(str(stage))
    assert all(mi.complete_job(j,combined,finished) for j in original['jobs'])
    assert len(finished)==1800 and len(combined)==18000
    for p,h in initial['inputs'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
    # Repeated complete arms bridge the changed worker count; no partial job supplies data.
    checks=[]
    for j in jobs:
        n=j['name']
        if mi.complete_job(j,games,rows):
            for ext in ['wins','units']:
                old=s/'quality614-wins'/(n+'.'+ext);new=stage/'wins'/(n+'.'+ext)
                checks.append(dict(job=n,kind=ext,exact=old.read_bytes()==new.read_bytes()))
    meta['replayed_complete_arm_checks']=checks
    assert all(v['exact'] for v in checks),'worker-count bridge changed existing outcomes/work'
    meta.update(status='COMPLETE',all_jobs_complete=True,combined_games=18000,completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save()
    (stage/'DONE').write_text('rc=0\n');print('resume630 OWNexit0; combined all1800/18000 complete',flush=True)
except BaseException as e:
    meta.update(status='FAILED',error=repr(e));save();raise
