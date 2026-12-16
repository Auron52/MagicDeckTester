"""Ordinary viewer profile, on immutable, freshly tested lifetime-cleanup PGO.

This is not exhaustive mulligan generation or a before/after experiment.
Runtime inputs are copied and pinned so independent source work can continue.
"""
import atexit
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time

P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-triad-codex'
B = P / 'build/scratch/claude-orchard/current-recovery-20261216'
PGO = B / 'triple-lifetime-pgo'
OUT = P / 'logs/Triple_Triad_viewer/baseline-lifetime-r7-20261216'
HELPER = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
SOURCE = '4030ae94203cc511537025efaf89959e366d53dc'
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
if '--launch' not in sys.argv:
    print('PREPARED: fixed1000/d5/b20/max8/seed2215001, static default/NO_GATE; four measured-memory workers, whole14GiB cap, host4GiB floor')
    sys.exit(0)

assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('baseline_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
build = json.loads((PGO / 'receipt.json').read_text())
assert build['stage'] == 'PGO_READY' and build['returncode'] == 0 and build['source'] == SOURCE
assert subprocess.check_output(['git','rev-parse','HEAD:src'], cwd=W, text=True).strip() == SOURCE
assert not subprocess.check_output(['git','status','--porcelain','--','src'], cwd=W, text=True).strip()
assert '5195 passed | 0 failed' in (B / 'triple-lifetime-unit.log').read_text()
prior = json.loads((P / 'logs/Triple_Triad_viewer/baseline-profile-r6-20261215/resource-reviewed.json').read_text())
assert prior['all_pins_exact'] and prior['exact_session_empty'] and prior['profile_absent']
assert prior['own_bytes'] == 13074804736 and prior['cap_bytes'] == 12 * GIB
diagnosis = json.loads((B / 'triple-native-memory-case2-23/receipt.json').read_text())
assert diagnosis['stage'] == 'DIAGNOSIS_INCOMPLETE'
assert not guard.session_members(diagnosis['child_pid'])
assert (B / 'triple-native-memory-case2-23/owner-stop-intent.json').exists()
assert not OUT.exists()
OUT.mkdir()
inputs = OUT / 'inputs'
inputs.mkdir()
for name in ('mtg', 'mtg-analyze'):
    assert sha(PGO / name) == build['binaries'][name]['sha256']
    shutil.copy2(PGO / name, inputs / name)
for source, name in ((W / 'src/cards/data/cards.json', 'cards.json'),
                     (W / 'src/ai/data/heuristic_defaults.env', 'heuristic_defaults.env'),
                     (W / 'decks/Triple Triad/Triple Triad.cod', 'Triple Triad.cod')):
    shutil.copyfile(source, inputs / name)
assert sha(inputs / 'Triple Triad.cod') == '1700a34d9be653ed9c5d2a7732c29154998aa9686e80602c638b5464cabec9a9'
profile = inputs / 'Triple Triad.profile.json'
pins = {str(p): sha(p) for p in [*inputs.iterdir(), Path(__file__), HELPER, PGO / 'receipt.json', B / 'triple-lifetime-unit.log',
                               P / 'decks/Triple Triad/Triple Triad.cod', P / 'build.lock', P / 'run4.pid']}
assert not profile.exists()
r = dict(owner='/root', backup='/root/postcompact_continuity_backup', pid=os.getpid(), started=now(),
         source=SOURCE, source_commit='335bf08fabc4ea0597e2f14296ea7ba9ae722c90', stage='WAIT_BIG',
         pins=pins, pgo_receipt=build, peak_committed_bytes=0,
         recipe=dict(games=1000, depth=5, budget_ms=20, max_turns=8, seed=2215001, keep='static_default', hand_score_gate='NO_GATE'),
         exhaustive_mulligan_or_valueleaf_generation=False, baseline_complete=False,
         resource_review='R6 stopped at own12GiB cap with13,074,804,736bytes and healthy host floors. Tested lifetime cleanup releases completed DFS scratch before base lists. Use14GiB now, retaining four workers after measured32/16-worker memory stops. No engine/compiler companion, no partial reuse, no wall-time cutoff. Memory benefit is unmeasured until this actual run. Host4GiB/swap10GiB/disk4GiB floors remain independent hard guards.',
         runtime_freeze='Immutable copied images/cards/deck/defaults; later source-only work cannot change this run. No PRIMARY/profile/viewer mutation.')
def save():
    tmp = OUT / 'receipt.json.tmp'
    tmp.write_text(json.dumps(r, indent=2) + '\n')
    tmp.replace(OUT / 'receipt.json')
def frozen():
    assert all(sha(Path(path)) == digest for path, digest in pins.items())
def mem():
    return {a.rstrip(':'): int(b)*1024 for a,b,*_ in (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
child, start, done = None, None, False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s,f: sys.exit(128+s))
save()
print(json.dumps({'READY': True, 'pid': os.getpid(), 'receipt': str(OUT / 'receipt.json')}), flush=True)
with (P / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 18*GIB and m['SwapFree'] >= 10*GIB and shutil.disk_usage(P).free >= 5*GIB
    frozen()
    affinity = sorted(os.sched_getaffinity(0))
    machine_workers = int(subprocess.check_output(['nproc'], text=True))
    assert machine_workers == len(affinity) and machine_workers >= 4
    cpus = affinity[:4]
    env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS')}
    env.update(MTG_RSS_CAP_GB='14', MTG_HEURISTIC_DEFAULTS_FILE=str(inputs / 'heuristic_defaults.env'))
    command = ['taskset', '--cpu-list', ','.join(map(str,cpus)), str(inputs / 'mtg-analyze'),
               str(inputs / 'Triple Triad.cod'), '--cards-json', str(inputs / 'cards.json'), '--seed', '2215001']
    r.update(command=command, machine_nproc=machine_workers, actual_workers=len(cpus),
             environment={k:env[k] for k in ('MTG_RSS_CAP_GB', 'MTG_HEURISTIC_DEFAULTS_FILE')})
    with (OUT / 'analysis.json').open('w') as out, (OUT / 'analysis.stderr').open('w') as err:
        child = subprocess.Popen(command, cwd=W, env=env, stdout=out, stderr=err, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        r.update(stage='RUNNING_STANDARD_BASELINE_PROFILE', child_pid=child.pid, child_starttime=start)
        save()
        print(json.dumps({'CHILD_READY': True, 'pid':child.pid, 'start':start}), flush=True)
        while child.poll() is None:
            m = mem()
            used = sum(p['rss_bytes']+p['swap_bytes'] for p in guard.session_members(child.pid))
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'],
                     host_swap_free_bytes=m['SwapFree'], host_disk_free_bytes=shutil.disk_usage(P).free)
            r['peak_committed_bytes'] = max(used, r['peak_committed_bytes'])
            if used > 14*GIB or m['MemAvailable'] < 4*GIB or m['SwapFree'] < 10*GIB or shutil.disk_usage(P).free < 4*GIB:
                r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now())
                save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                child.wait()
                raise RuntimeError('Own-session resource stop; preserve and review, never retry automatically')
            save()
            time.sleep(.5)
        rc = child.wait()
    r.update(returncode=rc, process_finished=now())
    save()
    assert rc == 0 and not guard.session_members(child.pid)
    frozen()
    result = json.loads((OUT / 'analysis.json').read_text())
    generated = json.loads(profile.read_text())
    stderr = (OUT / 'analysis.stderr').read_text()
    assert result['seed'] == 2215001 and generated['hand_score_threshold'] == -1e18
    assert generated['card_scores'] and result['card_scores'] == generated['card_scores']
    assert 'Card scores (1000 games, depth=5)' in stderr and 'Card-score progress: 1000/1000 games' in stderr
    assert 'Profile written to ' in stderr and 'Warning: could not write' not in stderr
    shutil.copyfile(profile, OUT / profile.name)
    r.update(stage='COMPLETE_BASELINE_REQUIRES_REVIEW', baseline_complete=True,
             profile_sha256=sha(profile), scored_cards=len(generated['card_scores']), finished=now())
    done = True
    save()
    print(json.dumps({k:v for k,v in r.items() if k not in ('pins','pgo_receipt')}), flush=True)
