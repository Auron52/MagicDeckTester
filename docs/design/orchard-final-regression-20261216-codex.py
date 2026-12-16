"""Run the ordinary smoke+regression tier once on a reviewed Orchard build.

No adoption, extra comparison cohort, automatic retry, or wall timeout.
"""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p = argparse.ArgumentParser()
p.add_argument('--build-receipt', type=Path, required=True)
p.add_argument('--attempt', required=True)
a = p.parse_args()
assert a.attempt.replace('-', '').isalnum()
P = Path('/workspaces/MagicDeckTester')
W = P/'.claude/worktrees/triple-orchard-delivery-20261216-codex'
O = P/'build/scratch/claude-orchard/current-recovery-20261216'/('final-regression-'+a.attempt)
assert not O.exists(), 'Preserve prior attempts; explicit changed-input review required'
build = json.loads(a.build_receipt.read_text())
assert build['stage'] == 'DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS' and build['returncode'] == 0
B = Path(build['binaries']['mtg']['path'])
sha = lambda f: hashlib.sha256(f.read_bytes()).hexdigest()
assert sha(B) == build['binaries']['mtg']['sha256']
git = lambda *x: subprocess.check_output(['git', *x], cwd=W, text=True).strip()
trees = {k: git('rev-parse', 'HEAD:'+k) for k in ('src','test')}
assert trees['src'] == build['source'] and trees['test'] == build['test']
refs = {str(f.relative_to(W)):sha(f) for f in sorted((W/'references').rglob('*.json'))}
assert refs
H = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
GIB = 1024**3
mem = lambda: {k.rstrip(':'):int(v)*1024 for k,v,*_ in (x.split() for x in Path('/proc/meminfo').read_text().splitlines())}
def frozen():
    assert {k:git('rev-parse','HEAD:'+k) for k in trees} == trees
    assert not git('status','--porcelain','--','src','test')
    assert sha(B) == build['binaries']['mtg']['sha256']
frozen(); O.mkdir()
shutil.copy2(B, O/'mtg.run'); B = O/'mtg.run'
(O/'reference-inputs.json').write_text(json.dumps(refs,indent=2)+'\n')
r = dict(owner='/root',backup='/root/postcompact_continuity_backup',pid=os.getpid(),
         started=now(),stage='WAIT_BIG',trees=trees,build_receipt=str(a.build_receipt),
         binary_sha256=sha(B),peak_bytes=0,adopted=False,extra_comparison=False)
def save():
    t=O/'receipt.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
child=None; start=None; done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen(); m=mem()
    assert m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=5*GIB
    workers=int(subprocess.check_output(['nproc'],text=True))
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_','VPC_','VIEWER_')) and k not in ('THREADS','REGRESSION_GT','REGRESSION_GT_LOGS','LD_PRELOAD','MALLOC_CONF')}
    env.update(MTG_BIN=str(B),MTG_PGO='0',MTG_BUILD_JOBS='2',MTG_TEST_COMPILE_JOBS='2',THREADS=str(workers),MTG_RSS_CAP_GB='14',PYTHONUNBUFFERED='1')
    command=['bash','test/regression.sh','--both']
    with (O/'run.log').open('w') as log:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_ORDINARY_SMOKE_AND_REGRESSION',command=command,workers=workers,child_pid=child.pid,child_starttime=start);save();print(json.dumps(r),flush=True)
        while child.poll() is None:
            m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable']);r['peak_bytes']=max(r['peak_bytes'],used);save()
            if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r['guard_fired']=now();save();raise RuntimeError('Own-session resource stop; preserve and review')
            time.sleep(1)
        rc=child.wait()
    assert not guard.session_members(child.pid)
    frozen(); assert all(sha(W/f)==h for f,h in refs.items())
    r.update(stage='COMPLETE_REQUIRES_PER_GAME_REVIEW',returncode=rc,finished=now(),log_sha256=sha(O/'run.log'))
    done=True;save();print(json.dumps(r),flush=True)
    raise SystemExit(rc)
