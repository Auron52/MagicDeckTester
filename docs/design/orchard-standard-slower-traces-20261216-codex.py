"""Replay only the completed ordinary tier's slower games on its preserved old engine."""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

P = Path('/workspaces/MagicDeckTester')
W = P/'.claude/worktrees/triple-orchard-delivery-20261216-codex'
O = P/'.claude/worktrees/triple-viewer-readiness-codex'
B = P/'build/scratch/claude-orchard/current-recovery-20261216/final-regression-ordinary-idle-repair'
receipt = B/'old-slower-traces.json'
assert not receipt.exists(), 'Preserve and review the earlier attempt'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
raw = B/'raw-per-game-deltas.json'
data = json.loads(raw.read_text())
normal = B/'receipt.json'
assert json.loads(normal.read_text())['stage'] == 'COMPLETE_REQUIRES_PER_GAME_REVIEW'
image = P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/mtg'
assert sha(image) == 'ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e'
old_source = '6b63bd916d387fd7efb42ac3a848d19021efab8b'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=O,text=True).strip() == old_source
jobs = []
pins = {str(raw): sha(raw), str(normal): sha(normal), str(image): sha(image)}
for item in data['searched_slower']:
    job = dict(item['job']); gi = item['gi']
    job.update(name=item['key']+'__gi'+str(gi)+'__old6b', games=1,
               seed=job['seed']+gi-job.get('game_index',0), game_index=gi)
    job.pop('weight',None)
    for key in ('deck','profile'):
        assert sha(W/job[key]) == sha(O/job[key]), job[key]
        for path in (W/job[key],O/job[key]): pins[str(path)] = sha(path)
    jobs.append(job)
assert len(jobs) == 22
manifest = B/'old-slower-traces-manifest.json'
manifest.write_text(json.dumps(dict(jobs=jobs),indent=2)+'\n')
pins[str(manifest)] = sha(manifest)
helper = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(helper) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard',helper)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
r = dict(owner='/root',pid=os.getpid(),stage='WAIT_BIG',started=now(),old_source=old_source,
         binary_sha256=sha(image),jobs=22,new_cohort=False,adopted=False,pins=pins)
def save():
    tmp=receipt.with_suffix('.tmp'); tmp.write_text(json.dumps(r,indent=2)+'\n'); tmp.replace(receipt)
def frozen():
    for name,digest in pins.items(): assert sha(Path(name)) == digest,name
def memory():
    return {a.rstrip(':'):int(b)*1024 for a,b,*_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
child=None; start=None; done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now()); save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f: exit(128+s))
save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen(); m=memory(); GIB=1024**3
    assert m['MemAvailable']>=14*GIB and m['SwapFree']>=10*GIB
    workers=int(subprocess.check_output(['nproc'],text=True))
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','H_','KM_','MULLGEN_'))}
    env['MTG_RSS_CAP_GB']='14'
    command=[str(image),'--batch',str(manifest),'--threads',str(workers),
             '--game-log-dir',str(B/'old-slower-wins'),'--game-trace-dir',str(B/'old-slower-traces')]
    with (B/'old-slower-traces.log').open('w') as log:
        child=subprocess.Popen(command,cwd=O,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_OLD_NORMAL_SLOWER_WITNESSES',command=command,
                 child_pid=child.pid,child_starttime=start,workers=workers,peak_bytes=0); save()
        print(json.dumps(r),flush=True)
        while child.poll() is None:
            m=memory(); used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable'])
            r['peak_bytes']=max(r['peak_bytes'],used); save()
            if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r['guard_fired']=now();save();raise RuntimeError('Own-session resource stop; review required')
            time.sleep(1)
        rc=child.wait()
    r.update(returncode=rc,finished=now());save()
    assert rc==0 and not guard.session_members(child.pid)
    frozen();done=True;r['stage']='COMPLETE_REQUIRES_GT_REPRODUCTION_AND_RULES_REVIEW';save()
    print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
