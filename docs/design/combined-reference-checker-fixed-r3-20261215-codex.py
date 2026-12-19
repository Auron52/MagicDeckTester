"""Guarded SL1 fixed-checker strict and emit-resolved parity for only the two failed references."""
import datetime, gzip, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, sys, time

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
O = P / 'build/scratch/combined-reference-checker-fixed-r3-20261215'
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
REFS = ['references/1_Drop_Burn/claude_s9_gi8.json',
        'references/Eldrazi_Displacer_Flicker/claude_s5_gi4.json']
ARMS = [('current6b', R, P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/mtg',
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
    os.chdir(R)
    binary = ARMS[0][2]
    env = dict(os.environ, MTG_BIN=str(binary))
    commands = [
        ('strict', [sys.executable, 'test/viewer_protocol_check.py', '--strict', '--threads', '1',
                    '--only', ','.join(ref.removeprefix('references/') for ref in REFS)]),
        ('resolved', [sys.executable, 'test/viewer_protocol_check.py', '--emit-resolved', *REFS])]
    for label, cmd in commands:
        with (O/(label+'-stdout.log')).open('w') as out, (O/(label+'-stderr.log')).open('w') as err:
            result = subprocess.run(cmd, cwd=R, env=env, stdout=out, stderr=err)
        print(json.dumps(dict(label=label, command=cmd, returncode=result.returncode)), flush=True)
        assert result.returncode == 0
    strict = (O/'strict-stdout.log').read_text()
    assert '(2 refs)' in strict and '2 repaired' in strict and '0 play-drift' in strict and '0 enum-gap' in strict
    rows = [json.loads(line) for line in (O/'resolved-stdout.log').read_text().splitlines()]
    assert len(rows) == 2
    for row in rows:
        assert row['ok'] and row['kind'] == 'repaired' and row['valve'] == '65536'
        prior = json.loads((P/'build/scratch/combined-reference-normalcap-r1-20261215'/
                           ('current6b-'+Path(row['path']).parent.name+'-resolved.json')).read_text())['collect']
        for key in ('deck','prof','seed','gi','force','side','mt','valve','resolved','frames'):
            assert row[key] == prior[key], (row['path'], key)
    (O/'stream-parity-reviewed.json').write_text(json.dumps(dict(
        strict_two_reference_pass=True, emit_two_reference_pass=True,
        exact_prior_normal65536_streams=True, reference_files=REFS),indent=2)+'\n')
    sys.exit(0)

assert '--launch' in sys.argv, 'Explicit launch required'
assert not O.exists(), 'Immutable attempt, preserve before recovery'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
guard = load('focused_guard', H)
assert sha(R/'test/viewer_protocol_check.py') == '1d10c48f615d1b3072b2da9d2dfc4a8036189a3ae29c37266261cb0c592d7d53'
assert sha(R/'test/viewer_protocol_check_unit.py') == '4e0d4aa888e717b6fc19ec77b845d1fd49f793aad0462e0f99f7b3474c7a90cf'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=R,text=True).strip() == '6b63bd916d387fd7efb42ac3a848d19021efab8b'
pins = {str(Path(__file__)):sha(__file__), str(H):sha(H)}
for name, cwd, binary, digest in ARMS:
    assert sha(binary) == digest
    files = [binary, cwd/'src/cards/data/cards.json', cwd/'test/viewer_protocol_check.py', cwd/'test/viewer_protocol_check_unit.py']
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
