"""Replay only the ten baseline digest changes with the existing cache-clear A/B.

Two serial pooled batches; no source/profile/GT changes and no table generation.
"""
import atexit
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import signal
import shutil
import subprocess
import time

ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
BASE = ROOT / 'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214'
OUT = BASE / 'baseline-off/digest-attribution'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/cmc-baseline-digest-attribution-r5-20261215')
HELPER = Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
BIN = ROOT / 'build/PGO/mtg'
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
assert not OUT.exists() and not SCRATCH.exists(), 'Immutable attribution attempt'
assert sha(BIN) == 'bdcd708a26b406decc2b56d05bb268a9baf969fcb6a0add9a059de582668ef06'
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('cmc_digest_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)

def rows(path):
    return {int(a): (int(b), c) for a, b, c in
            (line.split() for line in path.read_text().splitlines() if line.strip())}

jobs, differences = [], []
for tier in ('smoke', 'regression', 'overnight'):
    run = BASE / 'baseline-off/tier-evidence' / tier
    for job in json.loads((run / 'manifest.json').read_text())['jobs']:
        key = job['name']
        old = rows(BASE / 'original-gt' / f'{key}.wins')
        new = rows(run / 'wins' / f'{key}.wins')
        for gi, original in old.items():
            if original == new[gi]:
                continue
            assert original[0] == new[gi][0], 'This diagnostic is only for digest-only changes'
            name = f'{key}__gi{gi}'
            replay = dict(job, name=name, games=1, game_index=gi, seed=job['seed'] + gi)
            jobs.append(replay)
            differences.append({'name': name, 'case': key, 'game_index': gi,
                                'old': original, 'current': new[gi]})
assert len(jobs) == 10
OUT.mkdir()
SCRATCH.mkdir()
manifest = OUT / 'manifest.json'
manifest.write_text(json.dumps({'jobs': jobs}, indent=2) + '\n')
pins = {str(path): sha(path) for path in
        (manifest, BIN, ROOT / 'decks/CMC Burn/CMC Burn.profile.json',
         ROOT / 'decks/CMC Burn/CMC Burn.cod', ROOT / 'decks/CMC Burn/CMC Burn.buckets.json')}

def frozen():
    for key, expected in (('src', 'c9aec00fb0c0af967049a904d9ab6256edc08f6b'),
                          ('test', '439026659fda895bc4192a0fd46211f83f8864b9'),
                          ('scripts', 'cc85d3c2546dd9365c53839b43aa6c0834a24f52')):
        assert subprocess.check_output(['git', 'rev-parse', f'HEAD:{key}'], cwd=ROOT, text=True).strip() == expected
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts'], cwd=ROOT, text=True).strip()
    assert all(sha(Path(path)) == expected for path, expected in pins.items())

def memory():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}

def foreign_work(owned_sid=None):
    for path in Path('/proc').iterdir():
        if not path.name.isdigit():
            continue
        try:
            stat = (path / 'stat').read_text().split(') ', 1)[1].split()
            comm = (path / 'comm').read_text().strip()
            if stat[0] != 'Z' and int(stat[3]) != owned_sid and (comm.startswith('mtg') or comm in ('cc1plus', 'lto1', 'lto-wrapper', 'ninja')):
                return True
        except (FileNotFoundError, ProcessLookupError):
            pass
    return False

record = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'stage': 'PREPARED',
          'differences': differences, 'pins': pins, 'adoption': False, 'ground_truth_accepted': False}
save = lambda: (OUT / 'receipt.json').write_text(json.dumps(record, indent=2) + '\n')
child, start, done = None, None, False

def cleanup():
    if not done and child is not None and start is not None:
        guard.signal_owned_session(child.pid, start, signal.SIGKILL)
    if not done:
        record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()

atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda signum, frame: exit(128 + signum))
frozen()
save()
print(json.dumps({'READY': True, 'pid': os.getpid()}), flush=True)
with Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX)
    mem = memory()
    assert mem['MemAvailable'] >= 18 * 1024**3 and mem['SwapFree'] >= 10 * 1024**3
    assert shutil.disk_usage(ROOT).free >= 6 * 1024**3 and not foreign_work()
    for arm, value in (('default-clear', '1'), ('legacy-carry', '0')):
        frozen()
        scratch = SCRATCH / arm
        scratch.mkdir()
        env = {key: val for key, val in os.environ.items()
               if not key.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))}
        env.update(MTG_EXHAUSTIVE_PROFILE='none', MTG_BOTTOM_POST_CLEAR=value, MTG_RSS_CAP_GB='14')
        command = [str(BIN), '--batch', str(manifest), '--threads', '0', '--game-log-dir', str(scratch / 'wins')]
        with (scratch / 'batch.log').open('w') as out, (scratch / 'batch.err').open('w') as err:
            child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=out, stderr=err, start_new_session=True)
            start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
            record.update(stage='RUNNING', arm=arm, environment={key: env[key] for key in
                          ('MTG_EXHAUSTIVE_PROFILE', 'MTG_BOTTOM_POST_CLEAR', 'MTG_RSS_CAP_GB')},
                          child_pid=child.pid, child_starttime=start, actual_nproc=int(subprocess.check_output(['nproc'], text=True)))
            save()
            print(json.dumps({'CHILD_READY': True, 'arm': arm, 'pid': child.pid, 'starttime': start}), flush=True)
            while child.poll() is None:
                members, mem = guard.session_members(child.pid), memory()
                committed = sum(member['rss_bytes'] + member['swap_bytes'] for member in members)
                record.update(last_observed=now(), committed_bytes=committed,
                              host_available_bytes=mem['MemAvailable'])
                if committed > 14 * 1024**3 or mem['MemAvailable'] < 4 * 1024**3 or mem['SwapFree'] < 10 * 1024**3 or shutil.disk_usage(ROOT).free < 4 * 1024**3 or foreign_work(child.pid):
                    record.update(guard_fired=now())
                    save()
                    guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                    child.wait()
                    raise RuntimeError('Owned attribution resource guard')
                save()
                time.sleep(.5)
            assert child.wait() == 0 and not guard.session_members(child.pid)
        shutil.copytree(scratch, OUT / arm)
    for difference in differences:
        gi = difference['game_index']
        for arm, field in (('default-clear', 'current'), ('legacy-carry', 'old')):
            got = rows(OUT / arm / 'wins' / f"{difference['name']}.wins")
            assert got == {gi: tuple(difference[field])}, (arm, difference, got)
    frozen()
    record.update(stage='ALL_TEN_DIGESTS_ATTRIBUTED_TO_EXISTING_POST_MULL_CACHE_CLEAR', finished=now(),
                  default_reproduced=10, legacy_digest_recovered=10)
    done = True
    save()
    print(json.dumps({key: value for key, value in record.items() if key != 'pins'}), flush=True)
