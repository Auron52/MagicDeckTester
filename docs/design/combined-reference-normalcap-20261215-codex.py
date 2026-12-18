"""Read-only SL1 two-reference control at actual viewer65536 cap; no cap disabled."""
import datetime, gzip, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, sys, time

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
O = P / 'build/scratch/combined-reference-normalcap-r1-20261215'
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
REFS = ['references/1_Drop_Burn/claude_s9_gi8.json',
        'references/Eldrazi_Displacer_Flicker/claude_s5_gi4.json']
ARMS = [('old82', P, P/'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/mtg',
         'b1dd92c0ff65aec518c5fc89b4334b5552ecbba5dfdaa7fcd7203e90cbe2b16d'),
        ('current6b', R, P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/mtg',
         'ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e')]
GIB = 1024**3
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
def sha(p):
    with Path(p).open('rb') as f: return hashlib.file_digest(f, 'sha256').hexdigest()
def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    obj = importlib.util.module_from_spec(spec); spec.loader.exec_module(obj); return obj
def mem():
    return {a.rstrip(':'): int(b)*1024 for a,b,*_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
def save(r):
    p = O/'receipt.json.tmp'; p.write_text(json.dumps(r, indent=2)+'\n'); p.replace(O/'receipt.json')

if '--worker' in sys.argv:
    assert O.is_dir()
    for name, cwd, binary, digest in ARMS:
        os.chdir(cwd)
        assert sha(binary) == digest
        vpc = load('vpc_'+name, cwd/'test/viewer_protocol_check.py')
        vpc.MTG = str(binary)
        original = vpc._ReplaySession.replay
        for ref in REFS:
            tag = name + '-' + Path(ref).parent.name
            with gzip.open(O/(tag+'-frames.jsonl.gz'), 'wt') as frames:
                def traced(self, *a, **kw):
                    result = original(self, *a, **kw)
                    frames.write(json.dumps(dict(args=a, kwargs=kw, rc=result[0], output=result[1]))+'\n')
                    frames.flush()
                    return result
                vpc._ReplaySession.replay = traced
                collect = {}
                verdict = vpc.walk_reference(ref, collect=collect, valve='65536')
            vpc._ReplaySession.replay = original
            (O/(tag+'-resolved.json')).write_text(json.dumps(dict(verdict=verdict, collect=collect), indent=2)+'\n')
            print(json.dumps(dict(arm=name, ref=ref, verdict=verdict)), flush=True)
    sys.exit(0)

assert '--launch' in sys.argv, 'Explicit launch required'
assert not O.exists(), 'Immutable attempt, preserve before recovery'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
guard = load('focused_guard', H)
assert sha(P/'test/viewer_protocol_check.py') == sha(R/'test/viewer_protocol_check.py') == 'a08aeb7a82667ee2a3b2e697ce825158912c9475575da72f83b20c1c613f6b73'
pins = {str(Path(__file__)):sha(__file__), str(H):sha(H)}
for name, cwd, binary, digest in ARMS:
    assert sha(binary) == digest
    files = [binary, cwd/'src/cards/data/cards.json', cwd/'test/viewer_protocol_check.py']
    files += [cwd/ref for ref in REFS]
    for deck in ('1 Drop Burn', 'Eldrazi Displacer Flicker'):
        files += [p for p in (cwd/'decks'/deck).rglob('*') if p.is_file()]
    pins.update({str(p):sha(p) for p in files})
assert mem()['MemAvailable'] >= 8*GIB and mem()['SwapFree'] >= 10*GIB
assert shutil.disk_usage(P).free >= 5*GIB
O.mkdir()
(O/'input-pins.json').write_text(json.dumps(pins, indent=2)+'\n')
r = dict(owner='/root/combined_reference_verdict', backup='/root', started=now(),
         driver_pid=os.getpid(), driver_starttime=Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
         stage='PREPARED', input_pins_sha256=sha(O/'input-pins.json'), peak_committed_bytes=0,
         resource_policy='SL1; whole4GiB; host4GiB/swap10GiB/disk4GiB floors; initial8GiB RAM/5GiB disk',
         arm_cwds={name:str(cwd) for name,cwd,_,_ in ARMS})
save(r)
env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','VPC_','VIEWER_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env.update(MTG_RSS_CAP_GB='4', PYTHONUNBUFFERED='1')
cmd = ['bash', str(P/'scripts/box_lane.sh'), '--slots','1','--cap-gb','4','--',sys.executable,str(Path(__file__).resolve()),'--worker']
with (O/'stdout.log').open('w') as out, (O/'stderr.log').open('w') as err:
    child = subprocess.Popen(cmd, cwd=P, env=env, stdout=out, stderr=err, start_new_session=True)
    start = Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
    r.update(stage='RUNNING_FOCUSED_CONTROLS',child_pid=child.pid,child_starttime=start,command=cmd); save(r)
    print(json.dumps(dict(READY=True,pid=os.getpid(),child_pid=child.pid,child_starttime=start,output=str(O))),flush=True)
    try:
        while child.poll() is None:
            members = guard.session_members(child.pid); m = mem()
            used = sum(p['rss_bytes']+p['swap_bytes'] for p in members)
            r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],disk_free_bytes=shutil.disk_usage(P).free)
            r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
            if used>4*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r['guard_fired']=now(); save(r); raise RuntimeError('Owned resource floor/cap reached')
            save(r); time.sleep(.5)
        rc=child.wait()
        assert not guard.session_members(child.pid)
        r.update(returncode=rc,process_finished=now()); save(r)
        assert rc==0, 'Inspect preserved focused controls; no automatic retry'
        assert all(sha(p)==digest for p,digest in pins.items()), 'Pinned input changed'
        r.update(stage='COMPLETE_FOCUSED_CONTROLS_REVIEW_OWED',finished=now()); save(r)
    except BaseException:
        r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        child.wait(); r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now()); save(r); raise
print(json.dumps(r),flush=True)
