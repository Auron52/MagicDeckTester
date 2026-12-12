from pathlib import Path
import hashlib,json,os,re,shutil,subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
os.chdir(root)
meta=dict(resource_board_check=True,source_files={str(f):hashlib.sha256((root/f).read_bytes()).hexdigest() for f in [Path('src/ai/DecisionProviders.cpp'),Path('src/ai/HeuristicArm.h'),Path('test/unit/test_fluctuator_order.cpp')]},status='RUNNING',base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),workers=2,default='OFF',adoption=False)
def save(): (s8/'gate571.json').write_text(json.dumps(meta,indent=2)+'\n')
patch=subprocess.check_output(['git','diff','--','src','test/unit/test_fluctuator_order.cpp'])
(s8/'gate571.patch').write_bytes(patch)
meta['patch_sha256']=hashlib.sha256(patch).hexdigest()
for name,target in [('mtg','mtg-i80-fluct'),('mtg-test','mtg-test-i80-fluct')]:
    src=root/'build/Release'/name
    dst=s8/target
    assert not dst.exists(), dst
    shutil.copy2(src,dst)
    meta[target+'_sha256']=hashlib.sha256(dst.read_bytes()).hexdigest()
save()
env=dict(os.environ,MTG_RESOURCE_BOARD_CHECK='1',MTG_FD_ORACLE='1',MTG_MANA_SOLVER_PLAY_STATS='1',MTG_DUMP_UNITS='1')
env.pop('MTG_FLUCT_HOLLOW_FIRST',None)
def run(label,args):
    command_env=dict(env)
    if label in ('focus571','full571'):
        for flag in ('MTG_FD_ORACLE','MTG_MANA_SOLVER_PLAY_STATS','MTG_DUMP_UNITS'):
            command_env.pop(flag,None)
    with (s8/(label+'.out')).open('w') as out,(s8/(label+'.err')).open('w') as err:
        r=subprocess.run([str(x) for x in args],stdout=out,stderr=err,env=command_env)
    meta[label+'_exit']=r.returncode;save()
    assert r.returncode==0,(label,r.returncode)
    diagnostics=(s8/(label+'.err')).read_text()
    assert not re.search(r'(BOARD|ENABLER)-CHECK MISMATCH',diagnostics),label
    print(label+' OWNexit0',flush=True)
run('focus571',[s8/'mtg-test-i80-fluct','--test-case=Fluct*'])
run('full571',[s8/'mtg-test-i80-fluct'])
run('control571',[s8/'mtg-i80-fluct','--batch',s8/'rad546-new.json','--threads','2','--game-log-dir',s8/'control571-wins'])
rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
def rows(path): return {m[1]:list(m.groups()[1:5]) for m in rx.finditer(path.read_text())}
a=rows(s8/'rad546-new.out');b=rows(s8/'control571.out')
assert a==b and len(b)==68 and sum(int(x[0]) for x in b.values())==188
for suffix in ['wins','units']:
    old={f.name:f.read_bytes() for f in (s8/'rad546-new-wins').glob('*.'+suffix)}
    new={f.name:f.read_bytes() for f in (s8/'control571-wins').glob('*.'+suffix)}
    assert old==new and len(new)==68
assert '[fd-diverge]' not in (s8/'control571.err').read_text()
meta['control_all_188_outcomes_work_exact']=True;save()
run('fluct569',[s8/'mtg-i80-fluct','--batch',s8/'fluct569.json','--threads','2','--game-log-dir',s8/'fluct569-wins','--game-trace-dir',s8/'fluct569-traces'])
b=rows(s8/'fluct569.out')
assert len(b)==12 and sum(int(x[0]) for x in b.values())==408
for arm in ['off','A']:
    old_name='fluct563-'+arm+'-1060075'
    for flag in [0,1]:
        name='fluct569-'+arm+'-'+str(flag)+'-fresh'
        assert b[name]==rows(s8/('fluct563-'+str(flag)+'.out'))[old_name], name
        for suffix in ['wins','units']:
            assert (s8/'fluct569-wins'/(name+'.'+suffix)).read_bytes()==(s8/('fluct563-'+str(flag)+'-wins')/(old_name+'.'+suffix)).read_bytes(),name
for context in ['normal','deep']:
    for arm in [0,1]:
        for flag in [0,1]:
            name=f'fluct569-witness-{context}-{arm}-{flag}'
            assert float(b[name][1])==4-flag,name
run('fluct572',[s8/'mtg-i80-fluct','--batch',s8/'fluct572.json','--threads','2','--game-log-dir',s8/'fluct572-wins'])
r=rows(s8/'fluct572.out')
assert len(r)==56 and sum(int(x[0]) for x in r.values())==56
historic=[]
for gi in [3845,4461,7063,7623,4306,5294,7885]:
    for context in ['normal','deep']:
        for arm in ['off','A']:
            name=f'fluct572-{gi}-{context}-{arm}'
            old,new=(float(r[name+'-'+str(flag)][1]) for flag in [0,1])
            score=lambda w: w if w>0 else 9
            historic.append(dict(gi=gi,seed=11500001+gi,context=context,payment_arm=arm,off=old,on=new))
            assert score(new)<=score(old),(name,old,new)
for path,expected in meta['source_files'].items(): assert hashlib.sha256((root/path).read_bytes()).hexdigest()==expected,path
meta['historic_28_pairs']=historic
meta.update(status='COMPLETE',mixed_job_flags_408_games_match_initial_screen=True,historical_protection_games=56)
save();print(json.dumps(meta,indent=2),flush=True)
