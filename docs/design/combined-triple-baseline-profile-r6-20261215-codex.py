"""Generate only the ordinary Triple baseline profile on the reviewed final PGO.

The wrapper's independent cost/discard analyses are separate, still-unrun gates.
No exhaustive keep/bottom generation, recipe reduction, or manual profile fallback.
"""
import atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, sys, time

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
PGO = P / 'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215'
OUT = P / 'logs/Triple_Triad_viewer/baseline-profile-r6-20261215'
PHYSICAL = P / 'build/offmount/logs/Triple_Triad_viewer' / OUT.name
PROFILE = R / 'decks/Triple Triad/Triple Triad.profile.json'
HELPER = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
BUILD_TREES = {'src': '6b63bd916d387fd7efb42ac3a848d19021efab8b',
         'test': '72527a521a6ff5bdbd0f5dddda29887d95047acf',
         'scripts': 'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'}
# The isolated replay-checker correction changes only Python test files. The
# analyzer never reads test/. Keep the PGO's actual full build provenance above,
# and freeze its engine/build inputs throughout this scoring run. Do not relabel
# the old native test build with the later checker tree.
TREES = {key: BUILD_TREES[key] for key in ('src', 'scripts')}
GIB = 1024**3
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git', *a], cwd=R, text=True).strip()
if '--launch' not in sys.argv:
    print('PREPARED_NOT_LAUNCHED: actual reviewed combined PGO, normal fixed1000/d5/b20 baseline only')
    sys.exit(0)
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('baseline_guard', HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
review = json.loads((PGO / 'terminal-reviewed.json').read_text())
build = json.loads((PGO / 'receipt.json').read_text())
assert build['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and build['returncode'] == 0
assert review['source'] == TREES['src'] and review['ready_for_combined_verification'] is True
assert build['trees'] == BUILD_TREES
assert not PROFILE.exists() and not OUT.exists() and not PHYSICAL.exists()
PRIOR=P/'logs/Triple_Triad_viewer/baseline-profile-r4-20261215/receipt.json'
RESOURCE=PRIOR.with_name('resource-reviewed.json')
old=json.loads(PRIOR.read_text()); recovery=json.loads(RESOURCE.read_text())
assert old['guard_fired'] and old['host_disk_free_bytes']<4*GIB
assert old['peak_committed_bytes']<12*GIB and old['host_available_bytes']>4*GIB
assert recovery['recovery_workers']==4
assert recovery['all_pins_exact'] and recovery['exact_session_empty'] and recovery['profile_absent']
assert not guard.session_members(old['child_pid'])
MAINTENANCE=P/'logs/Triple_Triad_viewer/baseline-profile-r5-20261215/receipt.json'
maintenance=json.loads(MAINTENANCE.read_text())
assert maintenance['stage']=='MAINTENANCE_STOP_PRESERVED_NO_AUTO_RETRY'
assert not maintenance['baseline_complete'] and not guard.session_members(maintenance['child_pid'])
paths = [Path(__file__), PRIOR, RESOURCE, MAINTENANCE, HELPER, PGO / 'receipt.json', PGO / 'terminal-reviewed.json',
         PGO / 'mtg-analyze', R / 'src/cards/data/cards.json',
         R / 'src/analyzer/AnalyzerEngine.cpp', R / 'src/analyzer/main.cpp',
         R / 'decks/Triple Triad/Triple Triad.cod', P / 'decks/Triple Triad/Triple Triad.cod',
         P / 'build.lock', P / 'run4.pid']
pins = {str(p): sha(p) for p in paths}
assert sha(PGO / 'mtg-analyze') == build['binaries']['mtg-analyze']['sha256']
def frozen():
    assert {key: git('rev-parse', 'HEAD:' + key) for key in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'scripts')
    assert all(sha(Path(path)) == digest for path, digest in pins.items())
def mem():
    return {a.rstrip(':'): int(b)*1024 for a,b,*_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
frozen()
PHYSICAL.mkdir(parents=True); OUT.parent.mkdir(parents=True, exist_ok=True)
OUT.symlink_to(PHYSICAL, target_is_directory=True)
r = {'owner': '/root', 'backup': '/root/postcompact_continuity_backup', 'pid': os.getpid(),
     'driver_starttime': Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
     'started': now(), 'boot_id': Path('/proc/sys/kernel/random/boot_id').read_text().strip(), 'recovery': 'User confirmed compaction complete; fresh whole baseline, no reuse of maintenance-stopped R5', 'head': git('rev-parse','HEAD'), 'trees': TREES, 'pins': pins,
     'pgo_build_trees': BUILD_TREES,
     'checker_test_tree_at_start': git('rev-parse', 'HEAD:test'),
     'test_tree_scope': 'Independent Python replay-checker work is allowed; no test file is an analyzer runtime input. Native validation retains its original exact72527 tree.',
     'stage': 'WAITING_BIG', 'peak_committed_bytes': 0,
     'recipe': {'games':1000,'depth':5,'budget_ms':20,'seed':2215001,
                'max_turns':8,'hand_score_gate':'NO_GATE','keep':'static_default'},
     'cost_and_discard_diagnostics':'UNRUN_SEPARATE_GATES',
     'exhaustive_mulligan_or_valueleaf_generation':False,
     'disk_admission':'5GiB initial with fixed4GiB runtimefloor; profile-only output has24 cardscore vectors and short stderr, no compiler/pergame log data; legacy6GiB compiler buffer unnecessary here',
     'resource_policy':'Whole12GiB cap plus host4GiB floor; initial16GiB=cap+reserve. This is a tighter cap than prepared14GiB, permits bounded SL2 compiler companion; Execution affinity4 after32/16 memory stops and TWO eight-worker HOSTdisk stops as concurrent memory approached11-12GB. Reduce concurrent working sets; physical host allocation cause unknown. SAME1000/d5/b20 recipe, no prior partial results reused.'}
def save():
    tmp=OUT/'receipt.json.tmp'; tmp.write_text(json.dumps(r,indent=2)+'\n'); tmp.replace(OUT/'receipt.json')
child,start,done=None,None,False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:sys.exit(128+s))
save();print(json.dumps({'READY':True,'pid':os.getpid()}),flush=True)
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    m=mem()
    assert m['MemAvailable']>=16*GIB and m['SwapFree']>=10*GIB and shutil.disk_usage(P).free>=5*GIB
    machine_workers=int(subprocess.check_output(['nproc'],text=True));assert machine_workers==len(os.sched_getaffinity(0))
    cpus=sorted(os.sched_getaffinity(0))[:4];assert len(cpus)==4 and machine_workers==32
    workers=len(cpus)
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_'))
         and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS')}
    env['MTG_RSS_CAP_GB']='12'
    command=['taskset','--cpu-list',','.join(map(str,cpus)),str(PGO/'mtg-analyze'),'decks/Triple Triad/Triple Triad.cod',
             '--cards-json','src/cards/data/cards.json','--seed','2215001']
    r.update(command=command,actual_nproc=workers,machine_nproc=machine_workers,selected_affinity_cpus=cpus,concurrency_exception='Measured32-/16-worker memory capstops and repeated eight-worker hostDISKfloor drops at11-12GB ownRAM justify4workers for lower concurrent working sets; neither eight-worker attempt exceeded12GiB. Same1000/d5/b20/seeds, no partial results inherited',environment={'MTG_RSS_CAP_GB':'12'})
    frozen()
    with (OUT/'analysis.json').open('w') as out,(OUT/'analysis.stderr').open('w') as err:
        child=subprocess.Popen(command,cwd=R,env=env,stdout=out,stderr=err,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_STANDARD_BASELINE_PROFILE',child_pid=child.pid,child_starttime=start);save()
        print(json.dumps({'CHILD_READY':True,'pid':child.pid,'starttime':start,'workers':workers}),flush=True)
        while child.poll() is None:
            members,m=guard.session_members(child.pid),mem()
            used=sum(p['rss_bytes']+p['swap_bytes'] for p in members)
            r.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],
                     host_swap_free_bytes=m['SwapFree'],host_disk_free_bytes=shutil.disk_usage(P).free)
            r['peak_committed_bytes']=max(r['peak_committed_bytes'],used)
            if used>12*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(P).free<4*GIB:
                r.update(stage='GUARD_STOP_PRESERVE',guard_fired=now());save()
                guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait()
                raise RuntimeError('Own-session resource guard; preserve and review before any recovery')
            save();time.sleep(.5)
        rc=child.wait()
    r.update(returncode=rc,process_finished=now());save()
    assert rc==0 and not guard.session_members(child.pid)
    frozen()
    result=json.loads((OUT/'analysis.json').read_text())
    profile=json.loads(PROFILE.read_text())
    assert result['seed']==2215001 and profile['hand_score_threshold']==-1e18
    assert profile['card_scores'] and result['card_scores']==profile['card_scores']
    stderr=(OUT/'analysis.stderr').read_text()
    assert 'Card scores (1000 games, depth=5)' in stderr and 'Profile written to ' in stderr
    assert 'Warning: could not write' not in stderr
    assert not any('exhaustive' in p.name or 'keepmodel' in p.name for p in PROFILE.parent.iterdir())
    shutil.copyfile(PROFILE,OUT/PROFILE.name)
    r.update(profile_sha256=sha(PROFILE),profile_snapshot=str(OUT/PROFILE.name),
             scored_cards=len(profile['card_scores']),stage='COMPLETE_BASELINE_REQUIRES_REVIEW',finished=now())
    done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
