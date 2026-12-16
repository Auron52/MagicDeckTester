"""Guarded development build of a frozen Orchard candidate; never adoption."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

parser = argparse.ArgumentParser()
parser.add_argument('--source', required=True)
parser.add_argument('--attempt', default='')
targets = parser.add_mutually_exclusive_group()
targets.add_argument('--units', action='store_true')
targets.add_argument('--with-units', action='store_true')
args = parser.parse_args()
P = Path('/workspaces/MagicDeckTester')
W = P/'.claude/worktrees/triple-orchard-delivery-20261216-codex'
assert not args.attempt or (args.attempt.replace('-', '').isalnum() and '/' not in args.attempt)
B = P/'build/scratch/claude-orchard/current-recovery-20261216'/('plan-owned-build-'+args.source[:12]+('-'+args.attempt if args.attempt else ''))
B.mkdir(exist_ok=True)
phase = 'engines-and-units' if args.with_units else 'units' if args.units else 'engines'
receipt = B/(phase+'.json')
assert not receipt.exists(), 'Preserve and review prior attempts; no automatic retry'
helper = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert hashlib.sha256(helper.read_bytes()).hexdigest() == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', helper)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
git = lambda *a: subprocess.check_output(['git',*a],cwd=W,text=True).strip()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
frozen_test = git('rev-parse','HEAD:test')
def frozen():
    assert git('rev-parse','HEAD:src') == args.source
    assert not git('status','--porcelain','--','src')
    if args.units or args.with_units:
        assert git('rev-parse','HEAD:test') == frozen_test
        assert not git('status','--porcelain','--','test')
def memory():
    return {a.rstrip(':'):int(b)*1024 for a,b,*_ in (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
GIB = 1024**3
r = dict(owner='/root',backup='/root/postcompact_continuity_backup',pid=os.getpid(),
         source=args.source,phase=phase,stage='WAIT_BIG',started=now(),peak_bytes=0,
         compiler_workers=2,reason='Measured compiler peaks4.4GiB require bounded compile concurrency; no other big run.',
         adopted=False,units_run=False)
def save():
    tmp=receipt.with_suffix('.tmp'); tmp.write_text(json.dumps(r,indent=2)+'\n'); tmp.replace(receipt)
child=None; start=None; done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now()); save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f: exit(128+s))
save(); frozen()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen(); m=memory()
    assert m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=5*GIB
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_'))}
    env.update(MTG_BUILD_JOBS='2',MTG_TEST_COMPILE_JOBS='2')
    command=['bash','build.sh','release']
    if args.units: command += ['--','--target','mtg-regression-test']
    elif args.with_units: command += ['--','--target','mtg','mtg-analyze','mtg-regression-test']
    r.update(command=command,test=frozen_test,stage='BUILDING_DEVELOPMENT_CANDIDATE',machine_nproc=int(subprocess.check_output(['nproc'],text=True)))
    with (B/(phase+'.log')).open('w') as log:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(child_pid=child.pid,child_starttime=start); save(); print(json.dumps(r),flush=True)
        while child.poll() is None:
            m=memory(); used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable'])
            r['peak_bytes']=max(r['peak_bytes'],used)
            save()
            if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r['guard_fired']=now(); save()
                raise RuntimeError('Own-session resource stop; preserve and review')
            time.sleep(1)
        rc=child.wait()
    r.update(returncode=rc,finished=now()); save()
    assert rc==0 and not guard.session_members(child.pid)
    frozen()
    images=['mtg-regression-test'] if args.units else ['mtg','mtg-analyze']
    if args.with_units: images.append('mtg-regression-test')
    r['binaries']={name:dict(path=str(W/'build/Release'/name),sha256=hashlib.sha256((W/'build/Release'/name).read_bytes()).hexdigest()) for name in images}
    r.update(stage='DEVELOPMENT_BUILD_COMPLETE_REQUIRES_TESTS',finished=now()); done=True; save()
    print(json.dumps(r),flush=True)
