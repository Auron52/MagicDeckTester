"""Prepared, explicit post-generation CMC tier runner; never auto-accepts GT.

The caller supplies a reviewed current test tree after coverage/GT transitions.
The original PGO build's test pin remains provenance, not a demand to retrain
when only case counts or ground truth change. Source/scripts/engine remain fixed.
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
import time

ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
BASE = Path(__file__).parent
BINARY_SNAPSHOTS = Path('/workspaces/MagicDeckTester/build/scratch/cmc-adoption-r5-evidence-20261215')
PGO = Path('/workspaces/MagicDeckTester/build/scratch/coin-runtime-readiness-20261214/guarded-pgo-r4-fallback-big')
HELPER = Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
SOURCE = 'c9aec00fb0c0af967049a904d9ab6256edc08f6b'
SCRIPTS = 'cc85d3c2546dd9365c53839b43aa6c0834a24f52'
BUILD_TEST = '0d3eef11ffbac83c515f868f3af1ec8789eb1d2a'
GIB = 1024 ** 3
CAP, RESERVE, SWAP_RESERVE = 14 * GIB, 4 * GIB, 10 * GIB
DISK_ADMIT, DISK_RESERVE = 6 * GIB, 4 * GIB


def sha(p):
    with p.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def git(*args):
    return subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def memory():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}


def foreign_work(owned_sid=None):
    work = []
    for p in Path('/proc').iterdir():
        if not p.name.isdigit():
            continue
        try:
            stat = (p / 'stat').read_text().split(') ', 1)[1].split()
            comm = (p / 'comm').read_text().strip()
            if stat[0] == 'Z' or int(stat[3]) == owned_sid:
                continue
            if comm.startswith('mtg') or comm in ('cc1plus', 'lto1', 'lto-wrapper', 'ninja'):
                work.append({'pid': int(p.name), 'comm': comm, 'sid': int(stat[3]), 'starttime': stat[19]})
        except (FileNotFoundError, ProcessLookupError):
            pass
    return work


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('phase', choices=['baseline-off', 'table-on'])
parser.add_argument('--test-tree')
parser.add_argument('--launch', action='store_true')
args = parser.parse_args()
if not args.launch:
    print('PREPARED_NOT_LAUNCHED: requires reviewed generation, committed enlarged cases, explicit current --test-tree, and sole engine admission')
    raise SystemExit(0)
assert args.test_tree and len(args.test_tree) == 40
OUT = BASE / args.phase
OUT.mkdir(exist_ok=True)
assert not (OUT / 'receipt.json').exists(), 'Immutable attempt; preserve failure and review a forward recipe'
# Forward recipe consumes actual user-directed R5 generation; old attempts remain preserved.
generation_receipt = Path('/workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r5-user-buckets/CMC_Burn/generate/receipt.json')
POLICY_SHA = 'c213d2494ba45aed8dfeea3dc05eb56fa27bf9b1d931920458628f5745c3d58d'
assert BASE.stat().st_dev == ROOT.stat().st_dev, 'Adoption results/snapshots stay on host drive'
review_path = BASE / 'generation-reviewed.json'
review = json.loads(review_path.read_text())
assert review['hard_ab_and_artifact_review_passed'] is True
assert review['original_regression_evidence_preserved'] is True
assert review['generation_receipt_sha256'] == sha(generation_receipt)
generation = json.loads(generation_receipt.read_text())
assert generation['stage'] == 'CANONICAL_GENERATE_RETURNED_ZERO_REQUIRES_EVIDENCE_REVIEW'
assert generation['source'] == SOURCE and generation['test'] == BUILD_TEST and generation['returncode'] == 0
assert generation['host_disk_reserve_bytes'] == DISK_RESERVE
assert generation['journal_location'] == 'canonical host-drive deck folder'
assert generation['policy_sha256'] == POLICY_SHA and generation['expected_K'] == 17
assert review['policy_sha256'] == POLICY_SHA
settings_path = generation_receipt.parent.parent / 'settings/receipt.json'
settings = json.loads(settings_path.read_text())
assert settings['stage'] == 'COMPLETE_SETTINGS' and settings['returncode'] == 0
assert settings['measured_contract'] == {'expected_buckets': 17, 'mull_gen_depth': 1, 'mull_gen_budget_ms': 3}
pgo = json.loads((PGO / 'receipt.json').read_text())
assert pgo['stage'] == 'COMPLETE_FROZEN_PGO' and pgo['source'] == SOURCE and pgo['test'] == BUILD_TEST
binary = ROOT / 'build/PGO/mtg'
assert sha(binary) == pgo['binaries']['mtg']['sha256']
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('cmc_adoption_session_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
deck_dir = ROOT / 'decks/CMC Burn'
assert not (deck_dir / 'CMC Burn.value.json').exists()
assert sha(deck_dir / 'CMC Burn.buckets.json') == POLICY_SHA
assert json.loads((deck_dir / 'CMC Burn.profile.json').read_text())['value_play']['expected_buckets'] == 17
rows = [tuple(line.split()) for line in re.findall(r'^\s*"(cmcburn(?:2hg)?\s+[^"\n]+)"\s*$',
                                                  (ROOT / 'test/regression_cases.sh').read_text(), re.M)]
required = [('cmcburn2hg', '5', '2002', '75', '20')]
required += [('cmcburn', '5', str(seed), '425', '20') for seed in (4004, 5005, 6006, 7007)]
assert all(rows.count(row) == 1 for row in required), 'Reviewed coverage floor not installed'
baseline_review_path = BASE / 'expanded-baseline-reviewed.json'
if args.phase == 'table-on':
    baseline_review = json.loads(baseline_review_path.read_text())
    assert baseline_review['baseline_accepted_with_measured_cache_clear_digest_updates'] is True
    assert baseline_review['coverage_only_baseline_accepted'] is False
    assert baseline_review['existing_games_exact'] is False
    assert baseline_review['existing_win_turns_exact'] is True
    assert baseline_review['old_physical_games'] == 13800
    assert baseline_review['old_turn_and_digest_exact'] == 13790
    assert baseline_review['attributed_existing_digest_updates'] == 10
    assert baseline_review['forward_review_sha256'] == sha(BASE / 'baseline-off/expanded-off-reviewed.json')
    assert baseline_review['diagnostic_receipt_sha256'] == sha(BASE / 'baseline-off/digest-attribution/receipt.json')
    for relative, expected in baseline_review['accepted_gt_sha256'].items():
        assert sha(ROOT / relative) == expected, relative
    assert baseline_review['new_physical_games'] == 525
    assert baseline_review['current_test_tree'] == args.test_tree
paths = [Path(__file__), HELPER, review_path, generation_receipt, settings_path, binary,
         ROOT / 'src/cards/data/cards.json', *[p for p in deck_dir.iterdir() if p.is_file()]]
if args.phase == 'table-on':
    paths.extend([baseline_review_path, BASE / 'baseline-off/expanded-off-reviewed.json', BASE / 'baseline-off/digest-attribution/receipt.json'])
assert sha(BASE / 'original-gt-index.json') == '7ad2cdec6f49c87e7157a43f98faa80dd480220ad916085288f3b8c0779784f0'
paths.extend([BASE / 'original-gt-index.json', BASE / 'audit_coverage_extension.py',
              *sorted((BASE / 'original-gt').glob('*.wins'))])
pins = {str(p): sha(p) for p in paths}


def frozen():
    assert git('rev-parse', 'HEAD:src') == SOURCE
    assert git('rev-parse', 'HEAD:scripts') == SCRIPTS
    assert git('rev-parse', 'HEAD:test') == args.test_tree
    assert not git('status', '--porcelain', '--', 'src', 'scripts', 'test')
    assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == SOURCE
    for path, expected in pins.items():
        assert sha(Path(path)) == expected, path


record = {'owner': '/root', 'phase': args.phase, 'pid': os.getpid(), 'started': now(),
          'stage': 'WAITING_BIG', 'source': SOURCE, 'test': args.test_tree,
          'scripts': SCRIPTS, 'pgo_build_test_provenance': BUILD_TEST,
          'pins': pins, 'peak_committed_bytes': 0, 'adoption': False,
          'ground_truth_accepted': False, 'host_disk_admission_bytes': DISK_ADMIT,
          'host_disk_reserve_bytes': DISK_RESERVE}


def save():
    (OUT / 'receipt.json').write_text(json.dumps(record, indent=2) + '\n')


child, start, done = None, None, False


def cleanup():
    if not done and child is not None and start is not None:
        record['cleanup_signalled'] = guard.signal_owned_session(child.pid, start, signal.SIGKILL)
    if not done:
        record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY', failed=now())
        save()


atexit.register(cleanup)
signal.signal(signal.SIGTERM, lambda sig, frame: exit(128 + sig))
frozen()
save()
print(json.dumps({'READY': True, 'pid': os.getpid(), 'phase': args.phase}), flush=True)
with LOCK.open('a') as lock:
    while True:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            time.sleep(1)
            continue
        m, other = memory(), foreign_work()
        if not other and m['MemAvailable'] >= CAP + RESERVE and m['SwapFree'] >= SWAP_RESERVE and shutil.disk_usage(ROOT).free >= DISK_ADMIT:
            break
        fcntl.flock(lock, fcntl.LOCK_UN)
        record.update(stage='WAITING_ALONE_AND_MEMORY', foreign_work=other, updated=now())
        save()
        time.sleep(2)
    frozen()
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('MTG_', 'PGO_', 'MULLGEN_', 'KM_', 'H_'))
           and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS', 'REGRESSION_GT', 'REGRESSION_GT_LOGS')}
    env.update(MTG_BIN=str(binary), MTG_PGO_REQUIRE='1', MTG_RSS_CAP_GB='14', MTG_BUILD_JOBS='1', THREADS='0')
    if args.phase == 'baseline-off':
        env['MTG_EXHAUSTIVE_PROFILE'] = 'none'
    command = ['bash', 'test/regression.sh', '--smoke', '--regression', '--overnight', '--deck=cmcburn,cmcburn2hg']
    record.update(stage='RUNNING', alone_admission=now(), actual_nproc=int(subprocess.check_output(['nproc'], text=True)),
                  command=command, environment={k: v for k, v in env.items() if k.startswith(('MTG_', 'THREADS'))})
    with (OUT / 'phase.log').open('w') as log:
        child = subprocess.Popen(command, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
        record.update(child_pid=child.pid, child_starttime=start)
        save()
        print(json.dumps({'CHILD_READY': True, 'pid': child.pid, 'command': command}), flush=True)
        while child.poll() is None:
            members, m, other = guard.session_members(child.pid), memory(), foreign_work(child.pid)
            committed = sum(x['rss_bytes'] + x['swap_bytes'] for x in members)
            record.update(last_observed=now(), members=members, committed_bytes=committed,
                          host_available_bytes=m['MemAvailable'], host_disk_free_bytes=shutil.disk_usage(ROOT).free)
            record['peak_committed_bytes'] = max(record['peak_committed_bytes'], committed)
            if committed > CAP or m['MemAvailable'] < RESERVE or m['SwapFree'] < SWAP_RESERVE or record['host_disk_free_bytes'] < DISK_RESERVE or other:
                record.update(stage='GUARD_STOP_PRESERVE', foreign_work=other, guard_fired=now())
                save()
                guard.signal_owned_session(child.pid, start, signal.SIGKILL)
                child.wait()
                raise RuntimeError('Own session guard; preserve outputs, no automatic retry')
            save()
            time.sleep(.5)
        rc = child.wait()
    assert not guard.session_members(child.pid), 'Owned session outlived leader'
    frozen()
    record.update(returncode=rc, finished=now())
    # A canonical tier can return 1 for changed GT. Neither 0 nor 1 proves that
    # all expected games completed: inspect actual logs, manifests and wins.
    assert rc in (0, 1), 'Unexpected canonical exit; preserve and inspect'
    for tier in ('smoke', 'regression', 'overnight'):
        src = ROOT / 'test/logs' / tier
        assert (src / 'manifest.json').exists() and (src / 'mtg.run').exists()
        assert (src / 'manifest.json').stat().st_mtime >= datetime.datetime.fromisoformat(record['started']).timestamp(), 'Stale tier manifest'
        destination = OUT / 'tier-evidence' / tier
        shutil.copytree(src, destination, ignore=shutil.ignore_patterns('mtg.run'))
        snapshot = BINARY_SNAPSHOTS / args.phase / tier / 'mtg.run'
        snapshot.parent.mkdir(parents=True, exist_ok=True)
        assert not snapshot.exists(), 'Immutable binary snapshot'
        shutil.copyfile(src / 'mtg.run', snapshot)
        assert snapshot.stat().st_dev != ROOT.stat().st_dev, 'Executed snapshots stay on build volume'
        assert sha(snapshot) == pgo['binaries']['mtg']['sha256']
        (destination / 'mtg.run').symlink_to(snapshot)
        record.setdefault('binary_snapshots', {})[tier] = {'path': str(snapshot), 'sha256': sha(snapshot)}
    for tier in ('smoke', 'regression', 'overnight'):
        final_dir = OUT / 'final-results'
        final_dir.mkdir(exist_ok=True)
        shutil.copyfile(ROOT / f'test/results/{tier}.env', final_dir / f'{tier}.env')
        shutil.copyfile(ROOT / f'test/regression_result_{tier}.txt', final_dir / f'{tier}-result.txt')
    evidence = {str(p.relative_to(OUT)): sha(p) for p in (OUT / 'tier-evidence').rglob('*') if p.is_file()}
    (OUT / 'tier-evidence-sha256.json').write_text(json.dumps(evidence, indent=2) + '\n')
    record.update(stage='CANONICAL_TIERS_TERMINATED_REQUIRES_COMPLETE_EVIDENCE_REVIEW')
    done = True
    save()
    print(json.dumps({k: v for k, v in record.items() if k not in ('pins', 'members')}), flush=True)
