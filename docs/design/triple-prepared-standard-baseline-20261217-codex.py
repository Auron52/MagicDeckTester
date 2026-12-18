"""Genuine standard1000 with reviewed native, memory and exact parity evidence."""
import argparse, atexit, datetime, fcntl, hashlib, importlib.util, json, os
from pathlib import Path
import shutil, signal, subprocess, time

p = argparse.ArgumentParser()
p.add_argument('--build-receipt', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
p.add_argument('--source', required=True)
p.add_argument('--native-receipt', type=Path, required=True)
p.add_argument('--pair-receipt', type=Path, required=True)
p.add_argument('--worktree', type=Path)
p.add_argument('--native-unit-receipt', type=Path)
p.add_argument('--ci-review', type=Path)
a = p.parse_args()
P = Path('/workspaces/MagicDeckTester')
W = (a.worktree or P / '.claude/worktrees/triple-prepared-endpoint-20261217-codex').resolve()
assert W.is_relative_to(P / '.claude/worktrees')
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
O = a.output
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *x: subprocess.check_output(['git', *x], cwd=W, text=True).strip()
b = json.loads(a.build_receipt.read_text())
assert b['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and b['returncode'] == 0
assert b['source'] == a.source and len(a.source) == 40
assert {k: git('rev-parse', 'HEAD:' + k) for k in b['trees']} == b['trees']
assert not git('status', '--porcelain', '--', *b['trees'])
image = Path(b['binaries']['mtg-analyze']['path'])
assert sha(image) == b['binaries']['mtg-analyze']['sha256']
# Read-only prerequisites are checked before acquiring the one-big-run lock.
assert Path(b['worktree']).resolve() == W.resolve()
pins = {str(x): sha(x) for x in (a.build_receipt,
        a.build_receipt.with_name('terminal-reviewed.json'), image)}
receipt, review = a.native_receipt, a.native_receipt.with_name('terminal-reviewed.json')
n, v = json.loads(receipt.read_text()), json.loads(review.read_text())
assert n['returncode'] == 0
assert n['stage'] == 'ACTUAL_NATIVE_GAME_TERMINAL_REQUIRES_REVIEW'
assert n['original_index'] == 96 and n['native_seed'] == 5215097
assert v['case_completed'] and v['source'] == n['source']
assert v['receipt_sha256'] == sha(receipt) and v['all_pins_verified']
assert n['peak_bytes'] < 12*1024**3
peaks = [n['peak_bytes']]
pins.update({str(receipt): sha(receipt), str(review): sha(review)})
if a.native_unit_receipt:
    # The one-field hash fix reuses the prior memory measurement, not its
    # source-specific correctness verdict. The standard1000 rechecks case96.
    assert b['source'] == 'b023e4528f92245cac5e758e050664245f742928'
    assert n['source'] == 'de473bf8db2d7102e069c52dc60a0baee83d0f25'
    unit_review = a.native_unit_receipt.with_name('native-terminal-reviewed.json')
    un = json.loads(a.native_unit_receipt.read_text())
    uv = json.loads(unit_review.read_text())
    assert un['source'] == uv['source'] == b['source'] and un['returncode'] == 0
    assert un['test'] == uv['test'] == git('rev-parse', 'HEAD:test')
    assert uv['result'] == 'ACTUAL_NATIVE_UNIT_REVIEW_PASS'
    assert uv['receipt_sha256'] == sha(a.native_unit_receipt)
    assert uv['actual_processes_terminal'] and uv['new_target_hash_fixture_pass']
    assert uv['test_cases'] == 946 and uv['skipped'] == 0
    pins.update({str(x): sha(x) for x in (a.native_unit_receipt, unit_review)})
    # CI is asynchronous per CLAUDE.md; pin a completed verdict if available.
    if a.ci_review:
        cv = json.loads(a.ci_review.read_text())
        assert cv['result'] == 'EXACT_SOURCE_WINDOWS_CI_PASS'
        assert cv['source'] == b['source'] and cv['test'] == un['test']
        assert cv['all_required_steps_pass'] and cv['processes_terminal']
        pins[str(a.ci_review)] = sha(a.ci_review)
else:
    assert n['source'] == b['source']
pr, pv = a.pair_receipt, a.pair_receipt.with_name('terminal-reviewed.json')
pn, proof = json.loads(pr.read_text()), json.loads(pv.read_text())
assert pn['source'] == b['source'] and proof['source'] == b['source']
assert pn['stage'] == ('ACTUAL_SINGLE_CURRENT_TERMINAL_REQUIRES_REVIEW' if a.native_unit_receipt
                       else 'ACTUAL_PAIRED_TERMINAL_REQUIRES_REVIEW')
assert proof['receipt_sha256'] == sha(pr)
assert proof['wins_digests_work_and_cache_exact']
if a.native_unit_receipt:
    assert proof['result'] == 'ACTUAL_EXISTING30_TUTOR_HASH_REPLAY_EXACT'
    assert proof['games'] == 30 and proof['nonwall_census_rows'] == 251
    assert not proof['new_quality_cohort'] and not proof['old_arm_rerun']
else:
    assert proof['prior_c9dc_exact']
pins.update({str(pr): sha(pr), str(pv): sha(pv)})
assert not O.exists(), 'Preserve every attempt; no automatic retry'
O.mkdir(parents=True)
launcher = O/'launcher-original.py'
launcher.write_bytes(Path(__file__).read_bytes()); launcher.chmod(0o444)
pins[str(launcher)] = sha(launcher)
inputs = O/'inputs'; inputs.mkdir()
for source, name in ((W/'decks/Triple Triad/Triple Triad.cod', 'Triple Triad.cod'),
                     (W/'src/cards/data/cards.json', 'cards.json'),
                     (W/'src/ai/data/heuristic_defaults.env', 'heuristic_defaults.env')):
    shutil.copyfile(source, inputs/name)
    pins[str(inputs/name)] = sha(inputs/name)
H = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
pins[str(H)] = sha(H)
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
env = {k:v for k,v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_RSS_CAP_GB='14', MTG_HEURISTIC_DEFAULTS_FILE=str(inputs/'heuristic_defaults.env'))
command = ['taskset', '--cpu-list', str(min(os.sched_getaffinity(0))), str(image),
           str(inputs/'Triple Triad.cod'), '--cards-json', str(inputs/'cards.json'), '--seed', '2215001']
r = dict(owner='/root', pid=os.getpid(), started=now(), stage='WAIT_BIG', source=b['source'],
         command=command, pins=pins, workers=1, machine_nproc=int(subprocess.check_output(['nproc'],text=True)),
         whole_cap_gib=14, peak_bytes=0, adopted=False, worktree=str(W),
         recipe=dict(games=1000, depth=5, budget_ms=20, max_turns=8, seed=2215001,
                     keep='static_default', hand_score_gate='NO_GATE', exhaustive_mulligan=False),
         measured_native_peak_bytes=peaks,
         measured_native_peak_source=n['source'],
         concurrency_exception='One worker: recorded native96 requires multipleGiB; prior same-plan native48 needed11.49GiB.14GiB guard retains4GiB host/10GiB swap floors and includes retained working sets. Standard1000 itself rechecks15/48/61/96, without extra standalone witnesses. No recipe change.',
         allocator='Original; no LD_PRELOAD or MALLOC_CONF')
r['driver_starttime'] = Path(f'/proc/{os.getpid()}/stat').read_text().split(') ',1)[1].split()[19]
def save():
    t=O/'receipt.tmp'; t.write_text(json.dumps(r,indent=2)+'\n'); t.replace(O/'receipt.json')
def frozen():
    assert all(sha(Path(x)) == v for x,v in pins.items())
    assert {k: git('rev-parse', 'HEAD:' + k) for k in b['trees']} == b['trees']
    assert not git('status', '--porcelain', '--', *b['trees'])
def mem():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
child=None; start=None; done=False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',failed=now());save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen();save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen();m=mem()
    assert m['MemAvailable']>=18*1024**3 and m['SwapFree']>=10*1024**3 and shutil.disk_usage(P).free>=5*1024**3
    with (O/'run.stdout').open('w') as out,(O/'run.stderr').open('w') as err:
        child=subprocess.Popen(command,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_STANDARD_BASELINE',child_pid=child.pid,child_starttime=start);save()
        print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
        while child.poll() is None:
            m=mem();used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(child.pid))
            r.update(observed=now(),bytes=used,host_available_bytes=m['MemAvailable'])
            r['peak_bytes']=max(used,r['peak_bytes']);save()
            if used>14*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3 or shutil.disk_usage(P).free<4*1024**3:
                r['guard_fired']=now();save();raise RuntimeError('Own baseline resource guard')
            time.sleep(.5)
        r.update(returncode=child.wait(),finished=now());save()
    assert r['returncode']==0 and not guard.session_members(child.pid)
    frozen()
    profile=inputs/'Triple Triad.profile.json'
    generated=json.loads(profile.read_text());result=json.loads((O/'run.stdout').read_text())
    stderr=(O/'run.stderr').read_text()
    assert result['seed']==2215001 and generated['hand_score_threshold']==-1e18
    assert generated['card_scores'] and generated['card_scores']==result['card_scores']
    assert 'Card scores (1000 games, depth=5)' in stderr and 'Card-score progress: 1000/1000 games' in stderr
    assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
    shutil.copyfile(profile,O/profile.name);r['profile_sha256']=sha(profile)
    r.update(stage='ACTUAL_STANDARD_BASELINE_TERMINAL_REQUIRES_REVIEW',finished=now())
    done=True;save();print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
