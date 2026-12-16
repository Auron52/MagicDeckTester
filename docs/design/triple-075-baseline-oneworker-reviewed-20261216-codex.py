"""PREPARED ONLY: standard Triple recipe with one measured-memory worker after native15 completes."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import re, shutil, signal, subprocess, time

p=argparse.ArgumentParser()
p.add_argument('--pgo-receipt',type=Path,required=True)
p.add_argument('--mode',choices=('smoke','recovery','baseline'),required=True)
p.add_argument('--owner',default='/root')
p.add_argument('--backup',default='/root/resume_continuity_backup')
a=p.parse_args()
assert a.mode=='baseline', 'This reviewed attempt is baseline-only'
P=Path('/workspaces/MagicDeckTester')
legacy_worktree=P/'.claude/worktrees/triple-orchard-delivery-20261216-codex'
R=P/'build/scratch/claude-orchard/current-recovery-20261216'
census_dir=R/'triple-075-native-gi15-default-census'
census_receipt=census_dir/'receipt.json';census_review=census_dir/'terminal-reviewed.json'
census=json.loads(census_receipt.read_text());review=json.loads(census_review.read_text())
assert census['stage']=='DIAGNOSTIC_TERMINAL_REQUIRES_REVIEW'
assert review['case_completed'] and census['stop_reason']=='TARGET_NATIVE_GI0_COMPLETED'
assert census['peak_bytes']<10*1024**3, 'No automatic baseline after an unbounded single-case peak'
assert review['source']=='07517454902c77932a6e17e1bad31b72e413ded3'
build=json.loads(a.pgo_receipt.read_text())
W=Path(build.get('worktree',legacy_worktree))
assert W.resolve().is_relative_to(P/'.claude/worktrees') and (W/'CLAUDE.md').is_file()
assert build['stage']=='COMPLETE_CURRENT_SOURCE_PGO' and build['returncode']==0
assert build['source']==review['source'], 'Reviewed source must match resumed baseline'
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
git=lambda *x:subprocess.check_output(['git',*x],cwd=W,text=True).strip()
assert git('rev-parse','HEAD:src')==build['source'] and not git('status','--porcelain','--','src')
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('guard',H)
guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
O=(R/('combined-'+a.mode+'-'+build['source'][:12]) if a.mode!='baseline' else
   P/'logs/Triple_Triad_viewer'/('baseline-native-bank-'+build['source'][:12]+'-oneworker-after-native15-census'))
assert not O.exists(), 'Preserve prior attempts; no automatic retry'
O.mkdir(parents=True)
pins={str(a.pgo_receipt):sha(a.pgo_receipt),str(H):sha(H),str(Path(__file__)):sha(Path(__file__)),str(census_receipt):sha(census_receipt),str(census_review):sha(census_review)}
for name,item in build['binaries'].items():
    image=Path(item['path']);assert sha(image)==item['sha256']
    assert image.resolve().is_relative_to(P/'build')
    pins[str(image)]=sha(image)
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env['MTG_RSS_CAP_GB']='12'
recipe={}
if a.mode=='smoke':
    raw=R/'final-regression-ordinary-idle-repair/raw-per-game-deltas.json'
    recorded=json.loads(raw.read_text())['input_sha256']
    prior=O/'prior-40db-wins';prior.mkdir()
    smoke_wins=R/'combined-smoke-4b93020531b5/prior-40db-wins'
    if not smoke_wins.is_dir(): smoke_wins=legacy_worktree/'test/logs/smoke/wins'
    for f in smoke_wins.glob('*.wins'):
        assert sha(f)==recorded[str(legacy_worktree/'test/logs/smoke/wins'/f.name)]
        dest=prior/f.name;shutil.copyfile(f,dest);pins[str(dest)]=sha(dest)
    assert len(list(prior.glob('*.wins')))==307
    workers=int(subprocess.check_output(['nproc'],text=True))
    env.update(MTG_BIN=build['binaries']['mtg']['path'],MTG_PGO='0',THREADS=str(workers),MTG_BUILD_JOBS='2')
    command=['bash','test/regression.sh','--smoke']
    recipe=dict(canonical_smoke=True,new_cohort=False,comparison='Exact per-game byte comparison to completed40db smoke; original GT changes remain separately unaccepted.')
elif a.mode=='recovery':
    normal=R/'final-regression-ordinary-idle-repair'
    raw=normal/'raw-per-game-deltas.json'
    repro=normal/'old-slower-gt-reproduction.json'
    pins.update({str(raw):sha(raw),str(repro):sha(repro)})
    rows=json.loads(raw.read_text())['searched_slower']
    old=json.loads(repro.read_text())['games']
    jobs=[];aliases={};seen={};excluded=[]
    for row in rows:
        job=dict(row['job']);gi=row['gi']
        job.update(name=row['key']+'__gi'+str(gi)+'__current',games=1,
                   seed=job['seed']+gi-job.get('game_index',0),game_index=gi)
        # Emit original-setting witnesses early for the concurrent line review;
        # all work still shares one queue, with no phase barrier.
        job['weight']=1000000000
        for key in ('deck','profile'):
            pins[str(W/job[key])]=sha(W/job[key])
        jobs.append(job)
        if row['key']=='extraturns_regression_d5_s3003' and gi==41:
            witness=next(x for x in old if x['key']==row['key'] and x['gi']==gi)
            assert witness['actual_win']==row['new'] and witness['actual_digest']==row['new_digest']
            excluded.append(dict(key=row['key'],gi=gi,reason='Pre-existing: preserved old6b reproduces current40db win AND digest.'))
            continue
        deep=dict(job,depth=8,budget_ms=0,ignore_play_profile=True,weight=0)
        signature=json.dumps({k:v for k,v in deep.items() if k!='name'},sort_keys=True)
        if signature not in seen:
            deep['name']=row['key']+'__gi'+str(gi)+'__d8b0'
            seen[signature]=deep['name'];jobs.append(deep)
        aliases.setdefault(seen[signature],[]).append(dict(key=row['key'],gi=gi,old=row['old']))
    assert len(rows)==22 and len(aliases)==20 and len(jobs)==42 and len(excluded)==1
    manifest=O/'manifest.json';manifest.write_text(json.dumps(dict(jobs=jobs),indent=2)+'\n')
    pins[str(manifest)]=sha(manifest)
    (O/'case-map.json').write_text(json.dumps(dict(aliases=aliases,excluded=excluded,original_rows=rows),indent=2)+'\n')
    command=[build['binaries']['mtg']['path'],'--batch',str(manifest),'--threads','2',
             '--game-log-dir',str(O/'wins'),'--game-trace-dir',str(O/'traces')]
    workers=2
    recipe=dict(current_original_cases=22,deep_unique_cases=20,new_cohort=False,
                concurrency_exception='Prior unlimited Hinata/Stuffy runs approached14GiB with three workers; two workers under12GiB retain4GiB headroom after IDE reload leaves17.7GiB available.')
else:
    inputs=O/'inputs';inputs.mkdir()
    for source,name in ((W/'src/cards/data/cards.json','cards.json'),
                        (W/'src/ai/data/heuristic_defaults.env','heuristic_defaults.env'),
                        (W/'decks/Triple Triad/Triple Triad.cod','Triple Triad.cod')):
        shutil.copyfile(source,inputs/name);pins[str(inputs/name)]=sha(inputs/name)
    for source in (P/'build.lock',P/'run4.pid',P/'decks/Triple Triad/Triple Triad.cod'):
        pins[str(source)]=sha(source)
    env['MTG_HEURISTIC_DEFAULTS_FILE']=str(inputs/'heuristic_defaults.env')
    cpus=sorted(os.sched_getaffinity(0))[:1];assert len(cpus)==1
    command=['taskset','--cpu-list',','.join(map(str,cpus)),build['binaries']['mtg-analyze']['path'],
             str(inputs/'Triple Triad.cod'),'--cards-json',str(inputs/'cards.json'),'--seed','2215001']
    workers=1
    recipe=dict(games=1000,depth=5,budget_ms=20,max_turns=8,seed=2215001,
                keep='static_default',hand_score_gate='NO_GATE',exhaustive_mulligan=False,
                concurrency_exception=f'Original three-worker run hit12GiB guard. Original-allocator native15 completed at peak {census["peak_bytes"]} bytes; one worker retains measured headroom under12GiB. Same1000/d5/b20/max8/seed/staticNO_GATE recipe.')
GIB=1024**3
def frozen():
    assert all(sha(Path(x))==v for x,v in pins.items())
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
r=dict(owner=a.owner,backup=a.backup,pid=os.getpid(),started=now(),worktree=str(W),
       source=build['source'],mode=a.mode,stage='WAIT_BIG',pins=pins,recipe=recipe,
       whole_cap_gib=12,workers=workers,machine_nproc=int(subprocess.check_output(['nproc'],text=True)),peak_bytes=0,adopted=False)
def save():
    t=O/'receipt.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
child=None;start=None;done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen();save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen();m=mem()
    assert m['MemAvailable']>=16*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=5*GIB
    with (O/'run.stdout').open('w') as out,(O/'run.stderr').open('w') as err:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_'+a.mode.upper(),command=command,child_pid=child.pid,child_starttime=start);save();print(json.dumps(r),flush=True)
        while child.poll() is None:
            m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable']);r['peak_bytes']=max(used,r['peak_bytes']);save()
            if used>12*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r['guard_fired']=now();save();raise RuntimeError('Own-session resource stop; review required')
            time.sleep(1)
        rc=child.wait()
    r.update(returncode=rc,finished=now());save()
    assert (rc in (0,1) if a.mode=='smoke' else rc==0) and not guard.session_members(child.pid)
    frozen()
    if a.mode=='smoke':
        output=(O/'run.stdout').read_text()
        result=re.search(r'Result: (\d+) passed, (\d+) failed, (\d+) new',output)
        scenarios=re.search(r'Scenarios: (\d+) passed, (\d+) failed, (\d+) error',output)
        assert result and sum(map(int,result.groups()))==307
        assert scenarios and int(scenarios[1])>0 and scenarios.groups()[1:]==('0','0')
        assert '=== BATCH done (307 jobs,' in (W/'test/logs/smoke/batch.log').read_text()
        assert sha(W/'test/logs/smoke/mtg.run')==build['binaries']['mtg']['sha256']
        current=W/'test/logs/smoke/wins'
        before={f.name:sha(f) for f in prior.glob('*.wins')}
        after={f.name:sha(f) for f in current.glob('*.wins')}
        changed=[k for k in sorted(before.keys()|after.keys()) if before.get(k)!=after.get(k)]
        r['changed_smoke_wins_vs_40db']=changed
        save()
        assert not changed, 'Review actual changes before subsequent adoption'
    elif a.mode=='baseline':
        profile=inputs/'Triple Triad.profile.json'
        generated=json.loads(profile.read_text());result=json.loads((O/'run.stdout').read_text())
        stderr=(O/'run.stderr').read_text()
        assert result['seed']==2215001 and generated['hand_score_threshold']==-1e18
        assert generated['card_scores'] and generated['card_scores']==result['card_scores']
        assert 'Card scores (1000 games, depth=5)' in stderr and 'Card-score progress: 1000/1000 games' in stderr
        assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
        shutil.copyfile(profile,O/profile.name);r['profile_sha256']=sha(profile)
    r.update(stage='COMPLETE_REQUIRES_RESULT_REVIEW',finished=now());done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
