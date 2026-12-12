from pathlib import Path
import datetime, hashlib, json, re, sys

root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');stage=s/'quality630'
sys.path.insert(0,str(root/'scripts'));import mana_inplay as mi
initial=json.loads((s/'quality614-meta.json').read_text());resume=json.loads((stage/'meta.json').read_text())
assert initial['engine_own_exit']==137 and resume['status']=='COMPLETE' and resume['engine_own_exit']==0
jobs=json.loads((s/'quality614.json').read_text())['jobs'];canonical,finished=mi.read_results(str(stage))
assert len(jobs)==1800 and len(finished)==1800 and len(canonical)==18000
assert all(mi.complete_job(j,canonical,finished) for j in jobs)
retained=set(resume['retained_pairs']);owners={j['name']:0 if j['name'].split('__',1)[1] in retained else 1 for j in jobs}
attempts=[dict(out=s/'quality614.out',err=s/'quality614.err',wins=s/'quality614-wins',workers=32,engine_exit=137),dict(out=stage/'batch.out',err=stage/'batch.err',wins=stage/'wins',workers=16,engine_exit=0)]
summary_lines={};stat_lines={};fd=[];discarded_fd=[]
for ai,a in enumerate(attempts):
    for line in a['out'].read_text().splitlines():
        if m:=mi.JOBLINE.match(line.strip()):
            if owners[m['job']]==ai:summary_lines[m['job']]=line
    for line in a['err'].read_text().splitlines():
        if m:=mi.LINE.match(line.strip()):
            f=mi.parse_kv(m.group(1));n=f['job'];key=(n,int(f['ggi']))
            if owners[n]==ai:
                assert key not in stat_lines,key
                assert f==canonical[key],key
                stat_lines[key]=line
        if '[fd-diverge]' in line:
            f=dict(re.findall(r'(\w+)=(\S+)',line));entry=dict(attempt=ai,fields=f,raw=line)
            (fd if owners.get(f.get('job'))==ai else discarded_fd).append(entry)
assert len(summary_lines)==1800 and len(stat_lines)==18000
(s/'quality614-final.out').write_text('=== Normalized completed chunk triplets from attempts0/1 ===\n'+'\n'.join(summary_lines[j['name']] for j in jobs)+'\n')
(s/'quality614-final.err').write_text('\n'.join(stat_lines[(j['name'],gi)] for j in jobs for gi in range(j['game_index'],j['game_index']+j['games']))+'\n'+'\n'.join(v['raw'] for v in fd)+'\n')
dest=s/'quality614-final-wins';dest.mkdir(exist_ok=True)
for j in jobs:
    n=j['name'];a=attempts[owners[n]]
    for ext in ['wins','units']:
        source=a['wins']/(n+'.'+ext);target=dest/source.name
        assert source.is_file()
        if target.exists() or target.is_symlink():assert target.resolve()==source.resolve(),target
        else:target.symlink_to(source)
for p,h in initial['inputs'].items():assert hashlib.sha256((root/p).read_bytes()).hexdigest()==h,p
meta={k:v for k,v in initial.items() if k not in ['status','workers','engine_own_exit','error']}
meta.update(status='COMPLETE',all_jobs_complete=True,jobs=1800,games=18000,attempt_owners=owners,attempts=[dict(index=i,workers=a['workers'],engine_exit=a['engine_exit'],retained_jobs=sum(v==i for v in owners.values()),retained_games=10*sum(v==i for v in owners.values())) for i,a in enumerate(attempts)],last_resume_engine_exit=0,worker_bridge_checks=resume['replayed_complete_arm_checks'],normalized_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),fd_observations=len(fd),discarded_attempt_fd=discarded_fd,timing_scope='Every chunk triplet is owned by one attempt. Report balanced CPU separately by attempt/subset; no combined32/16-worker whole-cohort timing claim.')
(s/'quality614-final-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
print('merged complete1800/18000; retained11550 +resumed6450; FD',len(fd),'discarded-attempt FD',len(discarded_fd))
