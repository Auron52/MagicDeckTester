"""Review-only guarded census/d8 replacement; --launch is explicit, never chained.

Uses the reviewed validation limits and three-worker physical-memory exception.
The root must coordinate BIG after the matched diagnostic and quality review.
"""
import argparse
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import select
import shutil
import signal
import subprocess
import threading
import time

S = Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
W = Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude')
OLD = Path('/workspaces/MagicDeckTester/.claude/worktrees/orchard-old-claude')
Q = S / 'codex25-validation-review'
SRC = '407fe5c34a3f380e7aff756bad08d78589b62728'
OLD_SRC = 'ddbd8b0975404df0a0ccc3b96339f7b54979b6c1'
HASHES = {'candidate': '5d7b6af5bbdb21a4fa785d49c9906081b9aca2cab2d56cab381420e72c7e9eb7',
          'old': '2040d163cd88c25e18310cade0e4a634e8e81b915f6c96ef3a2ad6c67c49f472'}
spec = importlib.util.spec_from_file_location('reviewed_validation_guard', Q / 'run_guarded.py')
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def emit(path, kind, **details):
    row = dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), kind=kind, **details)
    with path.open('a') as out:
        out.write(json.dumps(row) + '\n')
    print(json.dumps(row), flush=True)


def child_environment_when_published(pid):
    # Linux closes exec's CLOEXEC pipe before publishing env_start/env_end.
    # A zero-bound snapshot is not an environment observation. The caller keeps
    # the exact pidfd waiter and all existing resource guards running meanwhile.
    proc = Path('/proc') / str(pid)
    stat = (proc / 'stat').read_text().split(') ', 1)[1].split()
    env_start, env_end = int(stat[47]), int(stat[48])  # /proc stat fields 50/51
    if env_start == 0 or env_end <= env_start:
        return None
    child_env = {}
    for item in (proc / 'environ').read_bytes().split(b'\0'):
        if b'=' not in item:
            continue
        key, value = item.decode().split('=', 1)
        if key.startswith('MTG_') or key in ('LD_PRELOAD', 'MALLOC_CONF'):
            assert key not in child_env, ('Duplicate child environment key', key)
            child_env[key] = value
    return child_env


def verify_frozen():
    guard.verify(json.loads((Q / 'coverage-audit.json').read_text()))
    pins = json.loads((Q / 'followup-audit.json').read_text())
    for relative, pin in pins['old_runtime_inputs'].items():
        path = OLD / relative; st = path.stat()
        assert dict(sha256=sha(path), size=st.st_size, mtime_ns=st.st_mtime_ns) == pin, (relative, 'old runtime input changed')
    for relative, names in pins['old_runtime_directories'].items():
        assert sorted(p.name for p in (OLD / relative).iterdir() if p.is_file()) == names
    assert sha(S / 'codex22-census-partitions.json') == pins['partitions_sha256']
    for path, digest in pins['census_manifests'].items():
        assert sha(Path(path)) == digest, (path, 'census manifest changed')
    for tree, source in ((W, SRC), (OLD, OLD_SRC)):
        assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=tree, text=True).strip() == source
        assert subprocess.run(['git', 'diff', '--quiet', 'HEAD', '--', 'src'], cwd=tree).returncode == 0
    assert sha(S / 'mtg-codex23-pgo') == HASHES['candidate']
    assert sha(S / 'mtg-old') == HASHES['old']
    measured_affinity = json.loads((S / 'codex24-memory/jemalloc-sparse/provenance.json').read_text())['affinity']
    assert sorted(os.sched_getaffinity(0)) == measured_affinity, 'Preserve measured full-affinity default cache budgets'


def geometry():
    parts = json.loads((S / 'codex22-census-partitions.json').read_text())
    assert len(parts) == 8
    cells = {}
    for part in parts:
        jobs = json.loads(Path(part['manifest']).read_text())['jobs']
        assert len(jobs) == part['games'] == (17 if part['deck'] == 'hinata' else 13)
        for job in jobs:
            key, arm = job['name'].rsplit('__', 1)
            assert arm == part['arm'] and job['games'] == 1
            bucket = cells.setdefault((part['deck'], key), {})
            assert arm not in bucket
            bucket[arm] = {k: v for k, v in job.items() if k not in ('name', 'flags')}
    assert len(cells) == 30
    for key, arms in cells.items():
        assert set(arms) == {'old', 'base', 'nr', 'ns'}, key
        assert all(job == arms['old'] for job in arms.values()), key
    return parts


def check_prerequisites(stage):
    verify_frozen()
    paired = json.loads((S / 'codex24-memory/comparison.json').read_text())
    assert paired['status'] == 'FOUR_NORMAL_MATCHED_PHYSICAL_GAMES' and paired['turn_digest_units_equal']
    union = json.loads((S / 'codex25-validation-complete/coverage.json').read_text())
    assert union['coverage'] == 'COMPLETE_DISJOINT' and union['jobs'] == 62 and union['games'] == 23545
    assert union['source'] == SRC and union['binary_sha256'] == HASHES['candidate']
    for name in ('codex22-comparison-slower.json', 'codex22-tier-slower.json', 'codex22-heldout-bar.json'):
        json.loads((S / name).read_text())
    if stage == 'census':
        return geometry()
    assert 'DONE rc=0' in (S / 'codex26-census-r2.status').read_text()
    json.loads((S / 'codex22-census-slower.json').read_text())
    # Forward all-slower revision: preserve searched-only artifacts and require
    # complete regenerated coverage of every heldout/tier/census slower alias.
    all_slower_pins = {'/workspaces/MagicDeckTester/build/scratch/claude-orchard/codex25-validation-review/prepare-d8-all-slower.py': '5a8deb7ab68968ac7292b7a78b8f1b8e2fbfde3d7cc0e489587dcf606801a334', '/workspaces/MagicDeckTester/build/scratch/claude-orchard/codex26-d8-all-slower.json': '568aeb1eefde6fb948fcc2acf2e719cc46031b12fe499c04d91458a6cbd1ac23', '/workspaces/MagicDeckTester/build/scratch/claude-orchard/codex26-d8-all-slower-requirements.json': '3beabfac0a1f146451555369ebf2768c4cd4129e640b224f62305958d93a56b4', '/workspaces/MagicDeckTester/build/scratch/claude-orchard/codex26-d8-all-slower-coverage.json': 'ebcde1b35d7378ea9720d5527d4bd422cb19549703cb790874d2d2cdebfd9e9a'}
    for path, digest in all_slower_pins.items():
        assert sha(Path(path)) == digest, (path, 'All-slower reviewed input changed')
    preparer_spec = importlib.util.spec_from_file_location('all_slower_preparer', Q / 'prepare-d8-all-slower.py')
    preparer = importlib.util.module_from_spec(preparer_spec)
    preparer_spec.loader.exec_module(preparer)
    prepared = preparer.verify()
    coverage = prepared['codex26-d8-all-slower-coverage.json']
    assert coverage['aliases'] == 264 and coverage['proof_jobs'] == 246
    assert coverage['counts']['depth0'] == 201 and coverage['counts']['searched'] == 63
    assert coverage['counts']['2hg_aliases'] == 17
    jobs = json.loads((S / 'codex26-d8-all-slower.json').read_text())['jobs']
    requirements = json.loads((S / 'codex26-d8-all-slower-requirements.json').read_text())
    assert len(jobs) == len({j['name'] for j in jobs}) and set(requirements) == {j['name'] for j in jobs}
    for j in jobs:
        assert j['games'] == 1 and j['depth'] == 8 and j['budget_ms'] == 0 and j['ignore_play_profile'] is True
        assert not any(k in j for k in ('abandon_units', 'abandon_seconds', 'max_game_sec', 'game_indices', 'skip_game_indices'))
        req = requirements[j['name']]
        assert req['required_turn'] == min(x['old_turn'] for x in req['aliases']) > 0
    # Obsolete b17 vanished in the IDE reload; preserve that classification,
    # never reuse it as a receipt or restart it. This run proves current SRC.
    return jobs


def run_process(directory, manifest, lock, old=False, census=False):
    verify_frozen()
    while True:
        fcntl.flock(lock, fcntl.LOCK_EX)
        h = guard.host()
        if h['host_available_kib'] >= guard.LIMITS['admission_available_kib'] and h['host_swap_free_kib'] >= guard.LIMITS['admission_swap_free_kib']:
            break
        fcntl.flock(lock, fcntl.LOCK_UN)
        time.sleep(15)
    verify_frozen()
    assert not any(k.startswith('MTG_') for k in os.environ), 'Decline inherited MTG environment'
    directory.mkdir()
    shutil.copy2(manifest, directory / 'manifest.json')
    assert sha(manifest) == sha(directory / 'manifest.json')
    binary = S / ('mtg-old' if old else 'mtg-codex23-pgo')
    command = [str(binary), '--batch', str(directory / 'manifest.json'), '--threads', '3', '--game-log-dir', str(directory / 'w')]
    if not census:
        command.append('--resume')  # Bank exact d8 records from first launch; no automatic retry.
    env = dict(os.environ, MTG_RSS_CAP_GB='18', LD_PRELOAD='/usr/lib/x86_64-linux-gnu/libjemalloc.so.2')
    env.pop('MALLOC_CONF', None)
    if census:
        env.update(MTG_BF_CENSUS='1', MTG_ROLLOUT_STATS='1', MTG_ORCHARD_TAP_SAME_STATE_CENSUS='1', MTG_ORCHARD_ROUTE_DEDUP_VERIFY='1')
    if old:
        env['MTG_PGO'] = '0'  # frozen historical reference, not a wall-time comparison
    meta = dict(command=command, source=OLD_SRC if old else SRC, binary_sha256=sha(binary), manifest_sha256=sha(directory / 'manifest.json'),
                threads=3, affinity=sorted(os.sched_getaffinity(0)), limits=guard.LIMITS, resume=not census,
                environment={k: v for k, v in env.items() if k.startswith('MTG_') or k in ('LD_PRELOAD', 'MALLOC_CONF')})
    guard.write_json(directory / 'provenance.json', meta)
    events = directory / 'status.jsonl'
    with (directory / 'out.txt').open('w') as out, (directory / 'err.txt').open('w') as err:
        child = subprocess.Popen(command, cwd=OLD if old else W, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=err)
        fd = waiter = completion_fd = None
        waiter_errors = []
        peak = low = 0
        maps_verified = guarded = environment_verified = False
        try:
            fd = os.pidfd_open(child.pid)
            assert sorted(os.sched_getaffinity(child.pid)) == sorted(os.sched_getaffinity(0))
            (directory / 'engine.pid').write_text(str(child.pid) + '\n')
            emit(events, 'ENGINE_READY', pid=child.pid)
            # Each fresh process has an independent exact-PID completion waiter.
            completion_fd = os.dup(fd)
            def completion_waiter():
                try:
                    poll = select.poll()
                    poll.register(completion_fd, select.POLLIN)
                    emit(events, 'COMPLETION_WAITER_READY', exact_pid=child.pid)
                    while not poll.poll(15000):
                        pass
                    emit(events, 'PROCESS_TERMINAL', exact_pid=child.pid)
                except BaseException as error:
                    waiter_errors.append(repr(error))
                finally:
                    os.close(completion_fd)
            waiter = threading.Thread(target=completion_waiter, daemon=True)
            waiter.start()
            while child.poll() is None:
                assert not waiter_errors, ('Completion waiter failed', waiter_errors)
                if not environment_verified:
                    child_env = child_environment_when_published(child.pid)
                    if child_env is not None:
                        assert child_env == meta['environment'], ('Exact child MTG_/allocator environment mismatch', child_env, meta['environment'])
                        guard.write_json(directory / 'verified-child-environment.json', child_env)
                        environment_verified = True
                        emit(events, 'EXACT_CHILD_ENVIRONMENT_VERIFIED', exact_pid=child.pid)
                sample = guard.process_sample(child.pid)
                if sample is None:
                    time.sleep(0.1)
                    continue
                peak = max(peak, sample['committed_kib'])
                if not maps_verified and sample['rss_kib'] > 20000:
                    maps = (Path('/proc') / str(child.pid) / 'maps').read_text()
                    assert 'libjemalloc' in maps, 'Expected physical allocator absent'
                    (directory / 'maps.txt').write_text(maps)
                    maps_verified = True
                    emit(events, 'ALLOCATOR_MAPS_VERIFIED', exact_pid=child.pid)
                with (directory / 'memory.jsonl').open('a') as memory:
                    memory.write(json.dumps(sample) + '\n')
                reason, low = guard.guard_reason(sample, low)
                if reason:
                    guard.write_json(directory / 'guard-stop.json', dict(sample, reason=reason, method='exact own child pidfd SIGTERM'))
                    emit(events, 'RESOURCE_GUARD', reason=reason, exact_pid=child.pid)
                    try:
                        signal.pidfd_send_signal(fd, signal.SIGTERM)
                    except ProcessLookupError:
                        pass
                    guarded = True
                    break
                time.sleep(2)
            rc = child.wait()
            waiter.join()
            assert not waiter_errors, ('Completion waiter failed', waiter_errors)
            assert environment_verified, 'No published exact child environment; decline normal evidence'
            assert maps_verified, 'No verified allocator map; decline normal evidence'
            if rc == 0:
                verify_frozen()
                assert sha(manifest) == sha(directory / 'manifest.json')
                emit(events, 'POSTRUN_FROZEN_INPUTS_VERIFIED')
        except BaseException as error:
            if child.poll() is None:
                try:
                    if fd is not None:
                        signal.pidfd_send_signal(fd, signal.SIGTERM)
                    else:
                        child.terminate()  # own still-unreaped Popen child
                except ProcessLookupError:
                    pass
                child.wait()
            if waiter is not None and waiter.ident is not None:
                waiter.join()
            elif completion_fd is not None:
                os.close(completion_fd)
            guard.write_json(directory / 'monitor-error.json', dict(error=repr(error), pid=child.pid, rc=child.returncode, method='fail-closed exact own child pidfd SIGTERM'))
            raise
        finally:
            if fd is not None:
                os.close(fd)
    guard.write_json(directory / 'result.json', dict(rc=rc, guarded=guarded, observed_peak_committed_kib=peak, maps_verified=maps_verified, environment_verified=environment_verified))
    (directory / 'DONE').write_text(str(rc) + '\n')
    emit(events, 'DONE', rc=rc)
    fcntl.flock(lock, fcntl.LOCK_UN)
    assert rc == 0 and not guarded, 'Hold incomplete stage; no automatic retry'


def launch(stage):
    data = check_prerequisites(stage)
    directory = S / ('codex26-census-r2' if stage == 'census' else 'codex26-d8-all-slower')
    assert not directory.exists(), 'Refuse duplicate immutable followup stage'
    status = S / ('codex26-census-r2.status' if stage == 'census' else 'codex26-d8-all-slower.status')
    with status.open('a') as out:
        out.write(datetime.datetime.now(datetime.timezone.utc).isoformat() + ' WAITING_BIG pid=' + str(os.getpid()) + '\n')
    with (S.parent / 'claude_box.lock').open('w') as lock:
        check_prerequisites(stage)
        try:
            if stage == 'census':
                directory.mkdir()
                for part in data:
                    run_process(directory / (part['deck'] + '-' + part['arm']), Path(part['manifest']), lock, old=part['arm'] == 'old', census=True)
            elif data:
                run_process(directory, S / 'codex26-d8-all-slower.json', lock)
            else:
                directory.mkdir()
                (directory / 'w').mkdir()
                (directory / 'DONE').write_text('0\n')
            with status.open('a') as out:
                out.write(datetime.datetime.now(datetime.timezone.utc).isoformat() + ' DONE rc=0\n')
        except BaseException:
            with status.open('a') as out:
                out.write(datetime.datetime.now(datetime.timezone.utc).isoformat() + ' DONE rc=1\n')
            raise


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('stage', choices=('census', 'd8'))
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument('--preflight', action='store_true')
    modes.add_argument('--selftest', action='store_true')
    modes.add_argument('--launch', action='store_true')
    args = parser.parse_args()
    if args.selftest:
        guard.selftest()
        verify_frozen()
        parts = geometry()
        print('FOLLOWUP_SELFTEST_PASS frozen pins,8 partitions/30 physical games/4 arms; no process launched')
    elif args.preflight:
        check_prerequisites(args.stage)
        print('FOLLOWUP_PREFLIGHT_PASS; no process launched')
    else:
        launch(args.stage)
