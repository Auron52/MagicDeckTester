"""Prepared frozen native units/59-counter controls; each phase needs root admission."""
import atexit
import datetime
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

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/orchard-hint-isolation-codex'
BUILD = PRIMARY / 'logs/Orchard_hint_isolation/build-r2-20261215'
BASE = PRIMARY / 'logs/Orchard_fold_path/r4-native-controls-20261215'
OLD_ROOT = PRIMARY / '.claude/worktrees/orchard-recover-claude'
HELPER = PRIMARY / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
TREES = {'src': 'f36cebff8f78a8f0074a6a963f817ec204e8e532',
         'test': '35e3cffe8f8f8f3647428c3ed2f5a19a6fac635b',
         'scripts': '6d493934546fa23fb797f7ca455aa5498e07c348'}
GIB = 1024 ** 3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()
phase = next((p for p in ('units', 'controls') if p in sys.argv), None)
assert phase and '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS') == '1'
OUT = PRIMARY / f'logs/Orchard_hint_isolation/{phase}-r2-20261215'
SCRATCH = PRIMARY / f'build/scratch/codex-orchard-hint-isolation/{phase}-r2-20261215'
assert not OUT.exists() and not SCRATCH.exists(), 'Immutable attempt; inspect failure before any recovery'
build = json.loads((BUILD / 'receipt.json').read_text())
assert build['stage'] == 'COMPLETE_RELEASE_BUILD_REQUIRES_TESTS' and build['returncode'] == 0
assert build['trees'] == TREES
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('orchard_validation_session_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
pins = {str(Path(__file__)): sha(Path(__file__)), str(HELPER): sha(HELPER),
        str(BUILD / 'receipt.json'): sha(BUILD / 'receipt.json')}
for path, fingerprint in build['pins'].items():
    assert sha(Path(path)) == fingerprint
    pins[path] = fingerprint
images = {name: Path(info['path']) for name, info in build['images'].items()}
for name, image in images.items():
    assert sha(image) == build['images'][name]['sha256']
    pins[str(image)] = sha(image)

jobs = []
if phase == 'controls':
    unit_receipt = PRIMARY / 'logs/Orchard_hint_isolation/units-r2-20261215/receipt.json'
    units = json.loads(unit_receipt.read_text())
    assert units['stage'] == 'COMPLETE_ORCHARD_FOCUSED_UNITS' and units['trees'] == TREES
    assert units['images'] == build['images']
    pins[str(unit_receipt)] = sha(unit_receipt)
    # Preserve the measured b50/51 proof separately from this additive census.
    prior_path = PRIMARY / 'logs/Orchard_hint_isolation/controls-r1-20261215/receipt.json'
    prior = json.loads(prior_path.read_text())
    assert prior['stage'] == 'COMPLETE_51_COUNTER_CONTROLS_REQUIRES_REVIEW'
    assert prior['trees'] == dict(TREES, src='b50ce33ce50d751f16106c0db042b41c00ae0fd6')
    assert prior['physical_games'] == 8 and prior['diagnostic_off_on_wins_units_byte_exact']
    pins[str(prior_path)] = sha(prior_path)
    for path, fingerprint in prior['pins'].items():
        assert sha(Path(path)) == fingerprint
        pins[path] = fingerprint
    for arm in ('candidate-off', 'candidate-on'):
        for p in sorted((prior_path.parent / arm / 'wins').glob('*')):
            assert p.suffix in ('.wins', '.units')
            pins[str(p)] = sha(p)
    baseline = json.loads((BASE / 'receipt.json').read_text())
    assert baseline['stage'] == 'COMPLETE_SHORT_CONTROLS_REQUIRES_COUNTER_INTERPRETATION'
    assert baseline['turns_digests_and_work_byte_exact'] and baseline['physical_games'] == 12
    pins[str(BASE / 'receipt.json')] = sha(BASE / 'receipt.json')
    for path, fingerprint in baseline['pins'].items():
        p = Path(path)
        assert sha(p) == fingerprint
        pins[path] = fingerprint
        if p.is_relative_to(OLD_ROOT):
            candidate = ROOT / p.relative_to(OLD_ROOT)
            assert sha(candidate) == fingerprint, candidate
            pins[str(candidate)] = fingerprint
    for deck in ('hinata', 'stuffy'):
        manifest = BASE / f'{deck}-r4-off/manifest.json'
        selected = json.loads(manifest.read_text())['jobs']
        assert len(selected) == 2 and all(j['games'] == 1 for j in selected)
        assert {j.get('opponent_heads', 1) for j in selected} == {1, 2}
        jobs.extend(selected)
        pins[str(manifest)] = sha(manifest)
        for job in selected:
            for suffix in ('.wins', '.units'):
                p = manifest.parent / 'wins' / (job['name'] + suffix)
                assert len(p.read_bytes().splitlines()) == 1
                pins[str(p)] = sha(p)
    assert len(jobs) == 4 and len({j['name'] for j in jobs}) == 4


def frozen():
    assert {k: git('rev-parse', 'HEAD:' + k) for k in TREES} == TREES
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts', 'cmake',
                   'CMakeLists.txt', 'CMakePresets.json', 'build.sh')
    assert all(sha(Path(p)) == h for p, h in pins.items())


def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}


frozen()
m = mem()
assert m['MemAvailable'] >= 12 * GIB and m['SwapFree'] >= 10 * GIB
assert shutil.disk_usage(PRIMARY).free >= 4 * GIB
OUT.mkdir(parents=True)
SCRATCH.mkdir(parents=True)
r = {'owner': '/root/orchard_r4_counter_verdict', 'backup': '/root', 'pid': os.getpid(),
           'pid_starttime': Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19],
     'phase': phase, 'stage': 'PREPARED', 'started': now(), 'trees': TREES,
     'pins': pins, 'images': build['images'], 'peak_committed_bytes': 0,
     'completed': [], 'adoption_or_quality_claim': False,
     'exception': 'Short candidate verification; one admitted small-lane worker; deterministic work comparison only'}


def save():
    p = OUT / 'receipt.json.tmp'
    p.write_text(json.dumps(r, indent=2) + '\n')
    p.replace(OUT / 'receipt.json')


child, start, done = None, None, False


def cleanup():
    if not done:
        if child is not None and start is not None:
            guard.signal_owned_session(child.pid, start, signal.SIGKILL)
        r.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()


atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda s, f: sys.exit(128 + s))
base_env = {k: v for k, v in os.environ.items()
            if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
            and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
base_env.update(MTG_RSS_CAP_GB='4', MTG_PGO='0')


def run(label, command, enabled=False):
    global child, start
    frozen()
    folder = SCRATCH / label
    folder.mkdir()
    env = dict(base_env)
    if phase == 'controls':
        env['MTG_DUMP_UNITS'] = '1'
    if enabled:
        env.update(MTG_BF_CENSUS='1', MTG_ROLLOUT_STATS='1',
                   MTG_ORCHARD_TAP_SAME_STATE_CENSUS='1', MTG_ORCHARD_ROUTE_DEDUP_VERIFY='1')
    with (folder / 'out.txt').open('w') as out, (folder / 'err.txt').open('w') as err:
        child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=out, stderr=err, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        r.update(stage='RUNNING_' + phase.upper(), label=label, command=command,
                 child_pid=child.pid, child_starttime=start,
                 child_environment={k: v for k, v in env.items() if k.startswith('MTG_')})
        save()
        print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'starttime': start, 'label': label}), flush=True)
        while child.poll() is None:
            used = sum(p['rss_bytes'] + p['swap_bytes'] for p in guard.session_members(child.pid))
            m = mem()
            r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
            r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
            if (used > 4 * GIB or m['MemAvailable'] < 8 * GIB or m['SwapFree'] < 10 * GIB
                    or shutil.disk_usage(PRIMARY).free < 4 * GIB):
                r.update(guard_fired=now())
                save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                child.wait()
                raise RuntimeError('Own validation stopped by admitted resource guard; preserve before recovery')
            save()
            time.sleep(.25)
        rc = child.wait()
    assert not guard.session_members(child.pid)
    r.update(last_returncode=rc)
    save()
    assert rc == 0
    child, start = None, None
    frozen()
    shutil.copytree(folder, OUT / label)
    return folder


save()
print(json.dumps({'READY': True, 'pid': os.getpid(), 'phase': phase}), flush=True)
if phase == 'units':
    folder = run('focused', [str(images['mtg-regression-test']), '--test-case=*Orchard*'])
    output = (folder / 'out.txt').read_text()
    cases = re.search(r'test cases:\s*(\d+)', output)
    assert cases and int(cases[1]) > 0 and 'Status: SUCCESS!' in output
    r.update(stage='COMPLETE_ORCHARD_FOCUSED_UNITS', test_cases=int(cases[1]), finished=now())
else:
    source = (ROOT / 'src/ai/TurnSolver.cpp').read_text()
    counter_block = source.split('namespace orchfoldpath\n{', 1)[1].split('namespace orchardproof', 1)[0]
    expected = re.findall(r'^            "(\w+)"', counter_block, re.M)
    assert len(expected) == len(set(expected)) == 59
    for label, enabled in (('candidate-off', False), ('candidate-on', True)):
        manifest = SCRATCH / (label + '-manifest.json')
        manifest.write_text(json.dumps({'jobs': jobs}, indent=2) + '\n')
        folder = run(label, [str(images['mtg']), '--batch', str(manifest), '--threads', '1',
                             '--game-log-dir', str(SCRATCH / label / 'wins')], enabled)
        shutil.copy2(manifest, OUT / label / 'manifest.json')
        output = (folder / 'out.txt').read_text()
        assert output.count('=== BATCH done (4 jobs, 4 games) ===') == 1
        results = re.findall(r'^(\S+): played=(\d+) avg=(\S+) digest=([0-9a-f]{16}) ms=(\d+) units=(\d+) cpu=(\d+)$', output, re.M)
        assert len(results) == 4 and {row[0] for row in results} == {j['name'] for j in jobs}
        assert all(int(row[1]) == 1 for row in results)
        result_units = {row[0]: int(row[5]) for row in results}
        fingerprints = {row[0]: (row[2], row[3]) for row in results}
        pairs = re.findall(r'^\[orchard-fold-path\] (\w+)=(\d+)$', (folder / 'err.txt').read_text(), re.M)
        assert [k for k, v in pairs] == (expected if enabled else [])
        counters = {k: int(v) for k, v in pairs}
        if enabled:
            for consumer in ('route', 'same'):
                assert counters[consumer + '_calls'] == sum(counters[consumer + k] for k in
                    ('_gate_declined', '_hint_context_ready', '_hint_context_declined'))
            assert counters['completed_lists'] == sum(counters[k] for k in
                ('active_lazy_declined', 'nonplain_list_declined', 'eligible_lists'))
            assert counters['foreign_other'] == (counters['foreign_other_known_union']
                                                  + counters['foreign_other_unattributed'])
            bits = [counters['foreign_other_' + suffix] for suffix in
                    ('cont_pending', 'dirty', 'dirty_meta', 'dirty_keys', 'dirty_hard_keys', 'collect_memo')]
            assert max(bits) <= counters['foreign_other_known_union'] <= sum(bits)
        for job in jobs:
            for suffix in ('.wins', '.units'):
                b = (folder / 'wins' / (job['name'] + suffix)).read_bytes()
                assert len(b.splitlines()) == 1 and int(b.split()[0]) == job['game_index']
                if suffix == '.wins':
                    assert len(b.split()) == 3 and re.fullmatch(rb'[0-9a-f]{16}', b.split()[2])
                    turn = int(b.split()[1])
                    expected_avg = f"{turn if turn > 0 else job['max_turns'] + 1:.4f}"
                    folded = 1469598103934665603
                    for byte in int(b.split()[2], 16).to_bytes(8, 'little'):
                        folded = ((folded ^ byte) * 1099511628211) & ((1 << 64) - 1)
                    assert fingerprints[job['name']] == (expected_avg, f'{folded:016x}')
                else:
                    assert len(b.split()) == 2 and int(b.split()[1]) == result_units[job['name']]
                if enabled:
                    assert b == (SCRATCH / 'candidate-off/wins' / (job['name'] + suffix)).read_bytes()
                assert b == (prior_path.parent / 'candidate-off/wins' / (job['name'] + suffix)).read_bytes()
        r['completed'].append({'label': label, 'physical_games': 4, 'counters': counters})
        save()
    changes = []
    for job in jobs:
        deck = 'hinata' if job['deck'].startswith('decks/Hinata/') else 'stuffy'
        row = {'name': job['name']}
        for suffix in ('.wins', '.units'):
            old = (BASE / f'{deck}-r4-off/wins' / (job['name'] + suffix)).read_bytes()
            new = (SCRATCH / 'candidate-on/wins' / (job['name'] + suffix)).read_bytes()
            row[suffix[1:]] = {'baseline': old.decode().strip(), 'candidate': new.decode().strip(),
                               'byte_exact': old == new}
        changes.append(row)
    r.update(stage='COMPLETE_59_COUNTER_CONTROLS_REQUIRES_REVIEW', physical_games=8,
             distinct_games=4, reused_baseline_physical_games=4,
             diagnostic_off_on_wins_units_byte_exact=True, b50_physical_wins_units_byte_exact=True,
             changes_vs_bd4=changes, finished=now())
frozen()
done = True
save()
print(json.dumps({k: v for k, v in r.items() if k not in ('pins', 'completed')}), flush=True)
