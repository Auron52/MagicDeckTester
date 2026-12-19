"""Prepared same-source82 production recovery; current e9 viewer gates are separate evidence."""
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
R = P / '.claude/worktrees/coin-menu-bound-codex'
O = P / 'logs/Coin_Flip_generation/production-recovery-20261215'
PHYSICAL = P / 'build/offmount/logs/Coin_Flip_generation' / O.name
PGO = P / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215'
CURRENT = P / 'logs/Coin_Flip_generation/menu-current-source-pgo-20261215'
REVIEW = P / 'build/scratch/codex-coin-menu-bound/recovery-review-20261215/old-complete-job-reviewed.json'
ORIGINAL = P / 'logs/Coin_Flip_generation/r6-tiebreak-20261215/receipt.json'
WORKER = Path(__file__).with_name('coin-production-recovery-worker-20261215-codex.py')
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB = 1024 ** 3
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
assert '--launch' in sys.argv and not O.exists() and not PHYSICAL.exists()
old, current = json.loads((PGO / 'receipt.json').read_text()), json.loads((CURRENT / 'receipt.json').read_text())
assert old['stage'] == current['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO'
assert old['trees']['src'] == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
assert current['trees']['src'] == 'e9c42b3882477bd3afcfa90235f7724f636b6e6b'
assert json.loads((CURRENT / 'terminal-reviewed.json').read_text())['ready_for_coin_verification']
parity = P / 'logs/Coin_Flip_generation/menu-autonomous-parity-20261215/reviewed.json'
assert json.loads(parity.read_text())['per_game_turn_digest_units_byte_exact'] is True
review = json.loads(REVIEW.read_text())
assert review['stage'] == 'ONE_COMPLETE_BASE_JOB_REUSABLE_FOR_SAME_SOURCE_PRODUCTION_COMPARISON'
original = json.loads(ORIGINAL.read_text())
assert original['stage'] == 'FAILED_PRESERVED_NO_AUTO_RETRY'
assert review['source'] == original['trees']['src'] == old['trees']['src']
assert original['pins'][str(PGO / 'mtg')] == old['binaries']['mtg']['sha256']
assert original['pins'][str(PGO / 'receipt.json')] == sha(PGO / 'receipt.json')
old_apparatus = {p: h for p, h in original['pins'].items() if Path(p).parent == P / 'decks/Coin Flip'}
assert old_apparatus and all(sha(Path(p)) == h for p, h in old_apparatus.items())
assert sorted(p.name for p in (P / 'decks/Coin Flip').iterdir() if p.is_file()) == sorted(Path(p).name for p in old_apparatus)
assert sha(PGO / 'mtg') == old['binaries']['mtg']['sha256']
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
assert subprocess.check_output(['git', 'rev-parse', old['head'] + ':src'], cwd=P, text=True).strip() == old['trees']['src']
defaults = P / 'src/ai/data/heuristic_defaults.env'
cards = P / 'src/cards/data/cards.json'
for path in (defaults, cards):
    blob = subprocess.check_output(['git', 'show', old['head'] + ':' + str(path.relative_to(P))], cwd=P)
    assert hashlib.sha256(blob).hexdigest() == sha(path)
paths = [Path(__file__), WORKER, H, PGO / 'receipt.json', PGO / 'mtg',
         CURRENT / 'receipt.json', CURRENT / 'terminal-reviewed.json', parity, REVIEW, ORIGINAL, defaults, cards,
         P / 'scripts/leaf_tiebreak_check.py', P / 'test/check_gt_logs.py',
         P / 'logs/leaf_tiebreak/coinflip-current-r6-20261215.json',
         P / 'logs/leaf_tiebreak/coinflip-current-r6-20261215.out',
         P / 'build.lock', P / 'run4.pid', P / 'decks/Triple Triad/Triple Triad.cod']
paths += [p for p in (P / 'decks/Coin Flip').iterdir() if p.is_file()]
pins = {str(p): sha(p) for p in paths}
names = sorted(p.name for p in (P / 'decks/Coin Flip').iterdir() if p.is_file())
def frozen():
    # The snapshot, consumed files and original committed source are the identity.
    # PRIMARY may land the independently reviewed viewer-only successor or new GT;
    # neither silently relabels this source82 comparison or changes its pinned inputs.
    assert all(sha(Path(p)) == h for p, h in pins.items())
    assert sorted(p.name for p in (P / 'decks/Coin Flip').iterdir() if p.is_file()) == names
def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
frozen()
PHYSICAL.mkdir(parents=True)
O.symlink_to(PHYSICAL, target_is_directory=True)
shutil.copyfile(defaults, O / 'heuristic_defaults.env')
assert sha(O / 'heuristic_defaults.env') == sha(defaults)
pins[str(O / 'heuristic_defaults.env')] = sha(defaults)
spec = importlib.util.spec_from_file_location('production_guard', H)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
r = dict(owner='/root', backup='/root/continuity_backup', pid=os.getpid(), started=now(),
         driver_starttime=Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19],
         engine_source=old['trees']['src'], current_viewer_source=current['trees']['src'],
         pins=pins, stage='WAITING_BIG', peak_committed_bytes=0, generation_ready=False,
         new_physical_games=23000, reused_complete_games=1000, per_game_resume_journals=True,
         scope='Frozen source82 production A/B with separately reviewed source82/e9 autonomous sample; no current-source relabeling')
def save():
    tmp = O / 'receipt.json.tmp'
    tmp.write_text(json.dumps(r, indent=2) + '\n')
    tmp.replace(O / 'receipt.json')
child, start, done = None, None, False
def cleanup():
    if child is not None and start is not None and guard.session_members(child.pid):
        guard.signal_owned_session(child.pid, start, signal.SIGKILL)
    if not done:
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', finished=now())
        save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
save()
with (P / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB and shutil.disk_usage(P).free >= 6 * GIB
    frozen()
    r['actual_nproc'] = int(subprocess.check_output(['nproc'], text=True))
    with (O / 'worker.log').open('w') as log:
        child = subprocess.Popen([sys.executable, str(WORKER), str(O)], cwd=P,
                                 stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_SOURCE82_PRODUCTION_RECOVERY', child_pid=child.pid, child_starttime=start)
        save()
        print(json.dumps(dict(READY=True, pid=os.getpid(), child_pid=child.pid, starttime=start)), flush=True)
        next_pin = 0
        while child.poll() is None:
            if time.monotonic() >= next_pin:
                frozen()
                next_pin = time.monotonic() + 10
            used = sum(p['rss_bytes'] + p['swap_bytes'] for p in guard.session_members(child.pid))
            m = mem()
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if used > 14 * GIB or m['MemAvailable'] < 4 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(P).free < 4 * GIB:
                r.update(guard_fired=now())
                save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                child.wait()
                raise RuntimeError('Owned production check stopped by resource guard; preserve journals before recovery')
            save()
            time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, worker_finished=now())
    save()
    assert rc == 0, 'Inspect preserved outputs; no automatic retry'
    frozen()
    r.update(stage='COMPLETE_SOURCE82_PRODUCTION_RECOVERY_REQUIRES_METRIC_AND_SLOWER_REVIEW', finished=now())
    done = True
    save()
    print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
