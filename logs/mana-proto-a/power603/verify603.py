from pathlib import Path
import concurrent.futures, datetime, hashlib, json, os, re, shutil, subprocess

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
os.chdir(root)
meta = dict(status='RUNNING', base_commit=subprocess.check_output(['git','rev-parse','HEAD'], text=True).strip(), workers=len(os.sched_getaffinity(0)), compiler='Release', purpose='development gate for canonical live power in board fingerprint')
files = ['src/ai/manasolve/ResourceSolver.cpp','test/unit/test_manasolve_resource.cpp']
meta['source_hashes'] = {p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in files}
for source, target in [('mtg','mtg-i84-power'),('mtg-test','mtg-test-i84-power')]:
    dst=s/target
    assert not dst.exists()
    shutil.copy2(root/'build/Release'/source,dst)
    meta[target+'_sha256']=hashlib.sha256(dst.read_bytes()).hexdigest()
(s/'verify603.patch').write_bytes(subprocess.check_output(['git','diff','--',*files]))
def save(): (s/'verify603.json').write_text(json.dumps(meta,indent=2)+'\n')
save()
def run(label,args,stats):
    env=dict(os.environ, MTG_RESOURCE_BOARD_CHECK='1',MTG_RSS_CAP_GB='28')
    env.pop('MTG_FLUCT_HOLLOW_FIRST',None)
    for k in ['MTG_FD_ORACLE','MTG_MANA_SOLVER_PLAY_STATS','MTG_DUMP_UNITS']:
        if stats: env[k]='1'
        else: env.pop(k,None)
    with (s/(label+'.out')).open('w') as out,(s/(label+'.err')).open('w') as err:
        r=subprocess.run([str(x) for x in args],stdout=out,stderr=err,env=env)
    err=(s/(label+'.err')).read_text()
    return label,dict(exit=r.returncode,board_mismatches=err.count('BOARD-CHECK MISMATCH'),enabler_mismatches=err.count('ENABLER-CHECK MISMATCH'),fd_divergences=err.count('[fd-diverge]'))
try:
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as ex:
        futures=[ex.submit(run,'full603',['bash','scripts/box_lane.sh','--slots','1','--cap-gb','3','--',s/'mtg-test-i84-power'],False),ex.submit(run,'parity603',['flock','/workspaces/MagicDeckTester/build/.heavy.lock',s/'mtg-i84-power','--batch',s/'parity593.json','--threads',str(meta['workers']),'--game-log-dir',s/'parity603-wins'],True)]
        for f in concurrent.futures.as_completed(futures):
            label,result=f.result();meta[label]=result;save();print(label+' '+json.dumps(result),flush=True)
            assert result['exit']==0 and result['board_mismatches']==0 and result['enabler_mismatches']==0,label
    rx=re.compile(r'(?m)^(.+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=\d+ units=(\d+) cpu=(\d+)')
    def rows(label):return {m[1]:m.groups()[1:5] for m in rx.finditer((s/(label+'.out')).read_text())}
    old,new=rows('parity593'),rows('parity603')
    assert set(old)==set(new) and len(new)==136 and sum(int(v[0]) for v in new.values())==652
    meta['summary_changes']=[dict(job=n,old=old[n],new=new[n]) for n in old if old[n]!=new[n]]
    meta['file_changes']={}
    for suffix in ['wins','units']:
        meta['file_changes'][suffix]=[f.name for f in (s/'parity593-wins').glob('*.'+suffix) if f.read_bytes()!=(s/'parity603-wins'/f.name).read_bytes()]
    fd=lambda label:sorted(line for line in (s/(label+'.err')).read_text().splitlines() if '[fd-diverge]' in line)
    assert fd('parity593')==fd('parity603')
    for p,h in meta['source_hashes'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
    meta.update(status='COMPLETE',completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
    save();print(json.dumps(meta,indent=2),flush=True)
except BaseException as e:
    meta.update(status='FAILED',error=repr(e));save();raise
