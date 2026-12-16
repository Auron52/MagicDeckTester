"""PREPARED NONADOPTABLE default-allocator native gi15 axis census; launch only after heap probe terminal review."""
import datetime, fcntl, hashlib, importlib.util, json, os, re, signal, subprocess, time
from pathlib import Path

P=Path('/workspaces/MagicDeckTester')
W=P/'.claude/worktrees/triple-native-spectacle-fix-20261216-codex'
R=P/'build/scratch/claude-orchard/current-recovery-20261216'
O=R/'triple-075-native-gi15-default-census'
prior=P/'logs/Triple_Triad_viewer/baseline-native-bank-07517454902c'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
old=json.loads((prior/'receipt.json').read_text())
review=json.loads((prior/'terminal-reviewed.json').read_text())
assert old['guard_fired'] and review['result']=='ACTUAL_OWN_RESOURCE_GUARD_NO_PROFILE'
heap_prior=R/'triple-075-native-gi15-memory'
heap_receipt=heap_prior/'receipt.json'
assert json.loads(heap_receipt.read_text())['stage']=='DIAGNOSTIC_TERMINAL_REQUIRES_REVIEW'
heap_review=heap_prior/'terminal-reviewed.json'
assert heap_review.is_file(), 'Review the completed heap probe before another diagnostic'
assert old['source']=='07517454902c77932a6e17e1bad31b72e413ded3'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=W,text=True).strip()==old['source']
assert not subprocess.check_output(['git','status','--porcelain','--','src'],cwd=W,text=True).strip()
image=Path(old['command'][3]);assert image.name=='mtg-analyze'
allocator=Path('/usr/lib/x86_64-linux-gnu/libjemalloc.so.2')
H=P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec=importlib.util.spec_from_file_location('guard',H);guard=importlib.util.module_from_spec(spec);spec.loader.exec_module(guard)
assert all(sha(Path(p))==v for p,v in old['pins'].items())
assert not O.exists(), 'Preserve attempts; no automatic retry'
O.mkdir();inputs=O/'inputs';inputs.mkdir()
for name in ('Triple Triad.cod','cards.json','heuristic_defaults.env'):
    (inputs/name).write_bytes((prior/'inputs'/name).read_bytes())
pins={str(p):sha(p) for p in (Path(__file__),prior/'receipt.json',prior/'terminal-reviewed.json',heap_receipt,heap_review,image,allocator,H,*inputs.iterdir())}
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env.update(MTG_RSS_CAP_GB='12',MTG_HEURISTIC_DEFAULTS_FILE=str(inputs/'heuristic_defaults.env'),
           MTG_PREP_CENSUS='4',MTG_AXES_MEM_TRACE='1')
cpu=min(os.sched_getaffinity(0))
command=['taskset','--cpu-list',str(cpu),str(image),str(inputs/'Triple Triad.cod'),
         '--cards-json',str(inputs/'cards.json'),'--seed','2215016']
r=dict(owner='/root/resume_continuity_backup/takeover_continuity_backup/continuity_standby/continuity_backup/continuity_standby',pid=os.getpid(),
       started=now(),stage='WAIT_BIG',source=old['source'],command=command,pins=pins,environment={k:v for k,v in env.items() if k.startswith('MTG_') or k in ('LD_PRELOAD','MALLOC_CONF')},
       target_original_gi=15,target_native_gi=0,target_actual_seed=5215016,workers=1,
       concurrency_exception='Isolate the same native originalgi15 with the original allocator and existing print-only census; compare one live working set, not throughput.',
       mapping='Analyzer adds3000000 to CLI seed; SetupGame uses gi only for legacy passive lands, which are OFF here. No PopulateOpponentSpawns call in AnalyzerEngine::RunForRecords. Native0 at shifted seed has the original15 physical state.',
       profile_adoptable=False,baseline_recipe=False,adopted=False,peak_bytes=0)
def save():
    p=O/'receipt.tmp';p.write_text(json.dumps(r,indent=2)+'\n');p.replace(O/'receipt.json')
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    assert all(sha(Path(p))==v for p,v in pins.items())
    assert mem()['MemAvailable']>=16*1024**3 and mem()['SwapFree']>=10*1024**3
    with (O/'run.stdout').open('w') as out,(O/'run.stderr').open('w') as err:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_NATIVE_GI15_DEFAULT_CENSUS',child_pid=child.pid,child_starttime=start);save();print(json.dumps(r),flush=True)
        pending=b'';reason=None
        with (O/'run.stderr').open('rb') as reader:
            while child.poll() is None:
                pending+=reader.read();lines=pending.split(b'\n');pending=lines.pop()
                for line in lines:
                    match=re.fullmatch(rb'Card-score slow game: gi=(\d+) elapsed=(\d+)ms',line.strip())
                    if match:
                        r['observed_slow_game']={'gi':int(match[1]),'elapsed_ms':int(match[2])}
                        reason='TARGET_NATIVE_GI0_COMPLETED' if int(match[1])==0 else 'TARGET_COMPLETION_UNIDENTIFIED'
                    if b'Card-score progress:' in line and reason is None:reason='TARGET_COMPLETION_UNIDENTIFIED'
                m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
                r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable']);r['peak_bytes']=max(used,r['peak_bytes'])
                if used>12*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3:reason='RESOURCE_BOUND'
                save()
                if reason:
                    r.update(stop_reason=reason,stop_requested=now());save()
                    guard.signal_owned_session(child.pid,start,signal.SIGTERM)
                    for _ in range(20):
                        if child.poll() is not None:break
                        time.sleep(.25)
                    if child.poll() is None:guard.signal_owned_session(child.pid,start,signal.SIGKILL)
                    break
                time.sleep(.5)
        rc=child.wait()
    assert not guard.session_members(child.pid)
    assert all(sha(Path(p))==v for p,v in pins.items())
    r.update(stage='DIAGNOSTIC_TERMINAL_REQUIRES_REVIEW',returncode=rc,finished=now(),heap_profiles=[str(p) for p in O.glob('heap*')],scratch_profiles=[str(p) for p in inputs.glob('*.profile.json')]);save()
    print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
