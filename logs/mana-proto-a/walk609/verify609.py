from pathlib import Path
import concurrent.futures, datetime, hashlib, json, os, re, shutil, subprocess

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
os.chdir(root)
jobs=[]
for label in ['parity593','quality599','profile514-off','profile514-augnative']:
    jobs.extend(json.loads((s/(label+'.json')).read_text())['jobs'])
assert len(jobs)==164 and sum(j['games'] for j in jobs)==680
assert len({j['name'] for j in jobs})==len(jobs)
manifest=s/'walk609.json'
manifest.write_text(json.dumps(dict(jobs=jobs),indent=2)+'\n')
meta=dict(status='RUNNING',base_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),workers=len(os.sched_getaffinity(0)),purpose='Observe A model refusals above the old walk ceiling; no cut, no quality or CPU adoption claim')
files=['src/ai/TurnSolver.cpp','src/ai/manasolve/Play.cpp','src/ai/manasolve/Play.h','src/ai/manasolve/ResourceSolver.cpp','test/unit/test_manasolve_resource.cpp']
meta['source_hashes']={p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in files}
(s/'verify609.patch').write_bytes(subprocess.check_output(['git','diff','--',*files]))
for source,target in [('mtg','mtg-i86-walk-check'),('mtg-test','mtg-test-i86-walk-check')]:
    dst=s/target;assert not dst.exists();shutil.copy2(root/'build/Release'/source,dst)
    meta[target+'_sha256']=hashlib.sha256(dst.read_bytes()).hexdigest()
def save():(s/'verify609.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
def run(label,args,diagnostic):
    env=dict(os.environ,MTG_RSS_CAP_GB='28',MTG_RESOURCE_BOARD_CHECK='1')
    env.pop('MTG_FLUCT_HOLLOW_FIRST',None)
    for k in ['MTG_AUGMENT_WALK_CHECK','MTG_MANA_SOLVER_PLAY_STATS','MTG_FD_ORACLE','MTG_DUMP_UNITS']:
        if diagnostic:env[k]='1'
        else:env.pop(k,None)
    with (s/(label+'.out')).open('w') as out,(s/(label+'.err')).open('w') as err:
        r=subprocess.run([str(x) for x in args],stdout=out,stderr=err,env=env)
    err=(s/(label+'.err')).read_text()
    return label,dict(exit=r.returncode,board_mismatches=err.count('BOARD-CHECK MISMATCH'),enabler_mismatches=err.count('ENABLER-CHECK MISMATCH'),fd=err.count('[fd-diverge]'))
try:
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as ex:
        fs=[ex.submit(run,'full609',['bash','scripts/box_lane.sh','--slots','1','--cap-gb','3','--',s/'mtg-test-i86-walk-check'],False),ex.submit(run,'walk609',['flock','/workspaces/MagicDeckTester/build/.heavy.lock',s/'mtg-i86-walk-check','--batch',manifest,'--threads',str(meta['workers']),'--game-log-dir',s/'walk609-wins'],True)]
        for f in concurrent.futures.as_completed(fs):
            label,res=f.result();meta[label]=res;save();print(label+' '+json.dumps(res),flush=True)
            assert res['exit']==0 and res['board_mismatches']==0 and res['enabler_mismatches']==0,label
    rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
    def rows(label):return {m[1]:m.groups()[1:5] for m in rx.finditer((s/(label+'.out')).read_text())}
    old={**rows('parity603'),**rows('quality599')};new=rows('walk609')
    assert len(new)==164 and sum(int(v[0]) for v in new.values())==680
    meta['known_control_summary_changes']=[dict(job=n,old=v,new=new[n]) for n,v in old.items() if v!=new[n]]
    meta['known_control_file_changes']={}
    for suffix in ['wins','units']:
        changes=[]
        for baseline in ['parity603','quality599']:
            for p in (s/(baseline+'-wins')).glob('*.'+suffix):
                if p.read_bytes()!=(s/'walk609-wins'/p.name).read_bytes():changes.append(p.name)
        meta['known_control_file_changes'][suffix]=changes
    stats={}
    for line in (s/'walk609.err').read_text().splitlines():
        if not line.startswith('[mana-play] '):continue
        fields=dict(re.findall(r'(\w+)=(\S+)',line))
        if 'walk_check' in fields:
            stats[fields['job']+':'+fields['ggi']]=dict(job=fields['job'],ggi=int(fields['ggi']),wt=int(fields['wt']),counts=[int(x) for x in fields['walk_check'].split('/')])
    meta['walk_check_games']=stats
    meta['walk_check_totals']=[sum(v['counts'][i] for v in stats.values()) for i in range(5)]
    meta['engine_completion_games']=[v for v in stats.values() if v['counts'][3]>0]
    for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
    assert not meta['known_control_summary_changes'] and not any(meta['known_control_file_changes'].values()),'diagnostic changed known control play/work'
    assert meta['walk_check_totals'][0]>0,'diagnostic did not observe any widened selections'
    meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
    save();print(json.dumps({k:v for k,v in meta.items() if k!='walk_check_games'},indent=2),flush=True)
except BaseException as e:
    meta.update(status='FAILED',error=repr(e));save();raise
