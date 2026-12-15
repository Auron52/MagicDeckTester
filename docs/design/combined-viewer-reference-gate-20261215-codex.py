"""Run the whole saved-reference protocol gate against a reviewed combined PGO.

Prepared only. Root supplies a terminal official-PGO receipt; source provenance
comes from that receipt and must equal the current candidate throughout the run.
"""
import argparse
import atexit
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
GIB = 1024 ** 3
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()
def git(*args):
    return subprocess.check_output(['git', *args], cwd=R, text=True).strip()
def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--pgo-receipt', type=Path, required=True)
parser.add_argument('--output-name', required=True)
parser.add_argument('--launch', action='store_true')
args = parser.parse_args()
assert re.fullmatch(r'[a-zA-Z0-9_-]+', args.output_name)
if not args.launch:
    print('PREPARED_NOT_LAUNCHED: requires reviewed combined official PGO; all saved references, full nproc')
    sys.exit(0)
O = P / 'logs/Triple_Triad_viewer' / args.output_name
physical = P / 'build/offmount/logs/Triple_Triad_viewer' / args.output_name
assert not O.exists() and not physical.exists(), 'Immutable attempt; review before any recovery'
receipt_path = args.pgo_receipt.resolve()
pgo = json.loads(receipt_path.read_text())
assert pgo['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and pgo['returncode'] == 0
assert not pgo.get('guard_fired')
review_path = receipt_path.with_name('terminal-reviewed.json')
review = json.loads(review_path.read_text())
assert review.get('official_build_returncode') == 0
trees = {key: git('rev-parse', 'HEAD:' + key) for key in ('src', 'test', 'scripts')}
# A deliberate later GT acceptance changes test/ without changing the engine.
# Keep checker and binary provenance separate instead of relabeling the build.
assert pgo['trees']['src'] == trees['src'] and review['source'] == trees['src']
B = Path(pgo['binaries']['mtg']['snapshot'])
assert sha(B) == pgo['binaries']['mtg']['sha256']
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('combined_reference_guard', H)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
refs = sorted((R / 'references').rglob('claude_s*_gi*.json'))
assert refs, 'Never report a zero-reference pass'
expected_refs = []
for path in refs:
    parts = path.relative_to(R / 'references').parts
    if parts[0] == 'optimal':
        continue
    if parts[0] == 'suboptimal' and (R / 'references' / Path(*parts[1:])).exists():
        continue
    expected_refs.append(path)
assert expected_refs
tracked_decks = [R / name for name in git('ls-files', 'decks').splitlines()]
inputs = [Path(__file__), H, B, receipt_path, review_path,
          R / 'src/cards/data/cards.json', R / 'test/viewer_protocol_check.py',
          P / 'build.lock', P / 'run4.pid', P / 'decks/Triple Triad/Triple Triad.cod']
inputs += refs + [path for path in tracked_decks if path.is_file()]
pins = {str(path): sha(path) for path in inputs}
def frozen(full=False):
    assert {key: git('rev-parse', 'HEAD:' + key) for key in trees} == trees
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts', 'decks')
    if full:
        assert all(sha(Path(path)) == digest for path, digest in pins.items())

frozen(full=True)
physical.mkdir(parents=True)
O.parent.mkdir(parents=True, exist_ok=True)
O.symlink_to(physical, target_is_directory=True)
(O / 'input-pins.json').write_text(json.dumps(pins, indent=2) + '\n')
r = dict(owner='/root', backup='/root/continuity_backup', pid=os.getpid(),
         driver_starttime=Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19],
         started=now(), stage='WAITING_BIG', trees=trees, head=git('rev-parse', 'HEAD'),
         engine_trees=pgo['trees'],
         binary=str(B), input_pins_sha256=sha(O / 'input-pins.json'),
         reference_files_pinned=len(refs), peak_committed_bytes=0,
         expected_replayed_references=len(expected_refs),
         generation_ready=False, full_reference_gate_pass=False,
         resource_policy='One BIG full-nproc reference queue, whole session14GiB, host4GiB, SwapFree10GiB, disk4GiB')
def save():
    temporary = O / 'receipt.json.tmp'
    temporary.write_text(json.dumps(r, indent=2) + '\n')
    temporary.replace(O / 'receipt.json')
child, start, done = None, None, False
def cleanup():
    if not done:
        if child is not None and start is not None:
            r['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda sig, frame: sys.exit(128 + sig))
save()
with (P / 'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    m = mem()
    assert m['MemAvailable'] >= 18 * GIB and m['SwapFree'] >= 10 * GIB
    assert shutil.disk_usage(P).free >= 6 * GIB
    frozen(full=True)
    workers = int(subprocess.check_output(['nproc'], text=True))
    env = {key: value for key, value in os.environ.items()
           if not key.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'VPC_', 'VIEWER_'))
           and key not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
    env.update(MTG_BIN=str(B), MTG_RSS_CAP_GB='14', PYTHONUNBUFFERED='1')
    command = [sys.executable, 'test/viewer_protocol_check.py', '--strict', '--threads', str(workers)]
    r.update(actual_nproc=workers, command=command)
    with (O / 'stdout.log').open('w') as stdout, (O / 'stderr.log').open('w') as stderr:
        child = subprocess.Popen(command, cwd=R, env=env, stdout=stdout, stderr=stderr,
                                 start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_FULL_REFERENCE_PROTOCOL', child_pid=child.pid, child_starttime=start)
        save()
        print(json.dumps(dict(READY=True, pid=os.getpid(), child_pid=child.pid,
                              child_starttime=start, workers=workers)), flush=True)
        next_pin = 0
        while child.poll() is None:
            if time.monotonic() >= next_pin:
                frozen()
                next_pin = time.monotonic() + 10
            members, m = guard.session_members(child.pid), mem()
            used = sum(member['rss_bytes'] + member['swap_bytes'] for member in members)
            r.update(last_observed=now(), committed_bytes=used,
                     host_available_bytes=m['MemAvailable'], host_disk_free_bytes=shutil.disk_usage(P).free)
            r['peak_committed_bytes'] = max(used, r['peak_committed_bytes'])
            if (used > 14 * GIB or m['MemAvailable'] < 4 * GIB
                    or m['SwapFree'] < 10 * GIB or shutil.disk_usage(P).free < 4 * GIB):
                r.update(guard_fired=now())
                save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                child.wait()
                raise RuntimeError('Owned resource guard; preserve before recovery')
            save()
            time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(returncode=rc, process_finished=now())
    save()
    assert rc == 0, 'Inspect preserved whole-reference results before recovery'
    frozen(full=True)
    output = (O / 'stdout.log').read_text()
    summary = re.findall(r'^Viewer protocol: (.+)\((\d+) refs\)$', output, re.M)
    assert len(summary) == 1 and int(summary[0][1]) == len(expected_refs)
    assert not re.search(r'^\s+(?:CONTRACT-FAIL|ENUM-GAP|BOARD-DIVERGED|play-drift)\s', output, re.M)
    r.update(stage='COMPLETE_REFERENCE_PROTOCOL_REQUIRES_CLASS_AND_STDERR_REVIEW',
             summary=summary[0], finished=now(),
             stdout_sha256=sha(O / 'stdout.log'), stderr_sha256=sha(O / 'stderr.log'))
    # A normal strict checker accepts shuffle/mull drift. Root must inspect those
    # classes, stderr, expected resolved count and all outcomes before signing off.
    done = True
    save()
    print(json.dumps({key: value for key, value in r.items() if key != 'pins'}), flush=True)
