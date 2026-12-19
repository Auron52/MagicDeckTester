"""Short frozen Coin menu validation, guarded including Python JSON parsing.

All outputs are new BUILD-volume files; old failed attempts stay immutable.
This is focused development evidence, not artifact or full-default-game admission.
"""
import atexit
import datetime
import gc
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
R = P / '.claude/worktrees/coin-menu-bound-codex'
O = P / 'logs/Coin_Flip_generation/menu-focused-r3-20261215'
PHYSICAL = P / 'build/offmount/logs/Coin_Flip_generation' / O.name
BUILD = P / 'logs/Coin_Flip_generation/menu-bound-build-r2-20261215/receipt.json'
OLD = P / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/receipt.json'
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
SOURCE = 'e9c42b3882477bd3afcfa90235f7724f636b6e6b'
TEST = 'c0c30e5669214c6c80f4ae0186f705d050ceaa16'
GIB = 1024 ** 3
PREFIX = [1, 0, 0, 0, 0, 0, 0, 18, 0, 0]
DECK = R / 'decks/Coin Flip/Coin Flip.cod'
PROFILE = DECK.with_suffix('.profile.json')
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
git = lambda *args: subprocess.check_output(['git', *args], cwd=R, text=True).strip()
build = json.loads(BUILD.read_text())
assert build['stage'] == 'COMPLETE_RELEASE_BUILD_REQUIRES_TESTS' and build['returncode'] == 0
assert build['trees']['src'] == SOURCE and build['trees']['test'] == TEST
B = Path(build['images']['mtg']['path'])
old = json.loads(OLD.read_text())
assert old['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO'
BASE = OLD.parent / 'mtg'
assert sha(BASE) == old['binaries']['mtg']['sha256']


def worker():
    result = {'source': SOURCE, 'test': TEST, 'started': now(), 'generation_ready': False}
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('MTG_', 'PGO_')) and k not in ('LD_PRELOAD', 'MALLOC_CONF')}
    env.update(MTG_RSS_CAP_GB='3', MTG_PLAY_PLANS_CAP='0')

    def run(label, command, extra=None):
        child_env = dict(env)
        child_env.update(extra or {})
        (O / 'worker-progress.json').write_text(json.dumps({'stage': label, 'observed': now()}))
        out, err = O / (label + '.out'), O / (label + '.err')
        with out.open('w') as stdout, err.open('w') as stderr:
            rc = subprocess.call(command, cwd=R, env=child_env, stdout=stdout, stderr=stderr)
        return rc, out, err

    def command(binary, choices, extra=None):
        return [str(binary), str(DECK), '--claude-play', '--seed', '8003', '--game-index', '2',
                '--max-turns', '8', '--reveal', '6', '--profile', str(PROFILE),
                '--choices', ','.join(map(str, choices))] + (extra or [])

    def decision(rc, path):
        assert rc == 70, (rc, str(path))
        return json.loads(path.read_text().split('<<<CLAUDE_DECISION>>>', 1)[1]
                          .split('<<<END_DECISION>>>', 1)[0])

    def board(d):
        return d['turn'], d['phase'], d['me'], d['opponent']

    def singles(d):
        return {json.dumps(p['actions'][0], sort_keys=True): p
                for p in d['plans'] if len(p.get('actions', [])) == 1
                and p.get('casts') == [p['actions'][0].get('card')]
                and p['actions'][0].get('verb', 'cast') == 'cast'}

    rc, out, _ = run('native-units', [build['images']['mtg-regression-test']['path']])
    unit = out.read_text()
    assert rc == 0 and 'Status: SUCCESS!' in unit
    result['native_scoped_unit_cases'] = int(re.search(r'test cases:\s*(\d+)', unit)[1])
    result['new_estimator_tests_in_this_scoped_target'] = False

    rc, out, _ = run('source82-bounded-full-emission', command(BASE, PREFIX),
                     {'MTG_VIEWER_PLAN_CAP_POSITIONS': '8192'})
    baseline = decision(rc, out)
    expected_board = board(baseline)
    expected_singles = set(singles(baseline))
    gamble = [json.loads(k) for k in expected_singles if json.loads(k).get('card') == 'Gamble']
    assert len(gamble) > 1, 'The baseline must actually cover distinct Gamble alternatives'
    result['baseline_single_cast_alternatives'] = len(expected_singles)
    result['baseline_gamble_alternatives'] = len(gamble)
    del baseline
    gc.collect()

    rc, out, _ = run('candidate-default-full-emission', command(B, PREFIX))
    candidate = decision(rc, out)
    assert board(candidate) == expected_board
    offered = singles(candidate)
    assert expected_singles <= set(offered), sorted(expected_singles - set(offered))
    stitch = next(p for k, p in offered.items() if json.loads(k).get('card') == 'Stitch in Time')
    assert candidate['plans_truncated']['standalone_casts'] is True
    assert candidate['plans_truncated']['positions'] <= 65536
    ordinal = candidate['main_ordinal']
    # A concrete two-cast plan exercises the existing explicit cast-order channel.
    pair = next(p for p in candidate['plans'] if len(p.get('actions', [])) == 2
                and {a.get('card') for a in p['actions']} == {'Frenetic Efreet', 'Tavern Scoundrel'}
                and set(p.get('casts', [])) == {'Frenetic Efreet', 'Tavern Scoundrel'}
                and all(a.get('verb', 'cast') == 'cast' for a in p['actions'])
                and p.get('land') in (None, '', 'none'))
    order = list(reversed(pair['cast_order_canonical']))
    assert len(order) == 2 and set(order) == {'Frenetic Efreet', 'Tavern Scoundrel'}
    result.update(physical_state_exact=True, all_baseline_single_cast_alternatives_retained=True,
                  candidate_single_cast_alternatives=len(offered), plans_total=candidate.get('plans_total', len(candidate['plans'])),
                  truncation=candidate['plans_truncated'])
    stitch_index, pair_index = stitch['index'], pair['index']
    del candidate, offered, stitch, pair
    gc.collect()

    rc, again, _ = run('candidate-default-repeat', command(B, PREFIX))
    assert rc == 70 and sha(again) == sha(out), 'Independent replay JSON must be byte exact'
    result['independent_default_prefix_byte_exact'] = True

    rc, out, _ = run('commit-stitch', command(B, PREFIX + [stitch_index]))
    after = decision(rc, out)
    assert all(c['num'] != 48 for c in after['me']['hand']), 'Stitch cast was not realized'
    result['rescued_stitch_cast_realized'] = True
    del after

    rc, out, _ = run('commit-explicit-order', command(B, PREFIX + [pair_index],
                     ['--cast-order', str(ordinal) + ':' + '|'.join(order)]))
    after = decision(rc, out)
    # JSON rows are alphabetized (main.cpp JsonBattlefield); idx retains physical arrival order.
    ids = {'Frenetic Efreet': 15, 'Tavern Scoundrel': 58}
    arrivals = [c['num'] for c in sorted(after['me']['battlefield'], key=lambda c: c['idx'])
                if c.get('num') in ids.values()]
    assert arrivals == [ids[name] for name in order], (arrivals, order)
    result['explicit_cast_order_realized'] = order
    del after

    rc, out, _ = run('pin-stitch-and-gamble', command(B, PREFIX,
                     ['--full-enum', str(ordinal) + ':Stitch in Time|Gamble']))
    pinned = decision(rc, out)
    assert board(pinned) == expected_board
    assert expected_singles <= set(singles(pinned))
    result['pinned_prefix_single_cast_alternatives_retained'] = True
    del pinned
    gc.collect()

    rc, out, err = run('tiny-cap-visible-diagnostic', command(B, PREFIX),
                       {'MTG_VIEWER_PLAN_CAP_POSITIONS': '1'})
    assert rc not in (0, 70) and 'standalone cast choices' in (out.read_text() + err.read_text())
    result['tiny_cap_fails_explicitly'] = True

    rc, out, _ = run('ten-strict-coin-references',
                     [sys.executable, 'test/viewer_protocol_check.py', '--strict', '--threads', '1', '--only', 'Coin_Flip'],
                     {'MTG_BIN': str(B)})
    assert rc == 0
    assert '[only: 10 ref(s)' in out.read_text(), 'Selection must actually replay all ten references'
    result['strict_coin_reference_returncode'] = rc
    result.update(stage='COMPLETE_FOCUSED_MENU_CHECKS_REQUIRES_BROADER_GATES', finished=now(),
                  full_default_8_game_gate_pass=False, autonomous_equivalence_pass=False)
    (O / 'reviewed.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result), flush=True)


if '--worker' in sys.argv:
    worker()
    sys.exit(0)

assert '--launch' in sys.argv and os.environ.get('MTG_LANE_SLOTS') == '1'
assert not O.exists() and not PHYSICAL.exists(), 'Immutable attempt; review before recovery'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
paths = [Path(__file__), BUILD, OLD, H, BASE, DECK, PROFILE, R / 'test/viewer_protocol_check.py']
paths += [Path(p) for p in build['pins']]
paths += [Path(i['path']) for i in build['images'].values()]
references = list((R / 'references/Coin_Flip').glob('*.json'))
assert len(references) == 10
paths += references
pins = {str(p): sha(p) for p in paths}
for name, info in build['images'].items():
    assert sha(Path(info['path'])) == info['sha256']


def frozen():
    assert git('rev-parse', 'HEAD:src') == SOURCE and git('rev-parse', 'HEAD:test') == TEST
    assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
    assert all(sha(Path(p)) == h for p, h in pins.items())


def mem():
    return {a.rstrip(':'): int(b) * 1024 for a, b, *_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}


frozen()
m = mem()
assert m['MemAvailable'] >= 11 * GIB and m['SwapFree'] >= 10 * GIB
assert shutil.disk_usage(P).free >= 5 * GIB
PHYSICAL.mkdir(parents=True)
O.symlink_to(PHYSICAL, target_is_directory=True)
spec = importlib.util.spec_from_file_location('coin_menu_guard', H)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
r = {'owner': '/root', 'pid': os.getpid(), 'started': now(), 'stage': 'PREPARED',
     'driver_starttime': Path('/proc/self/stat').read_text().split(') ', 1)[1].split()[19],
     'source': SOURCE, 'test': TEST, 'pins': pins, 'peak_committed_bytes': 0,
     'exception': 'Short focused development check; one small-lane worker, own3GiB including Python parsing, host8GiB; no wall comparison or artifact admission',
     'generation_ready': False}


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
with (O / 'worker.log').open('w') as log:
    child = subprocess.Popen([sys.executable, str(Path(__file__)), '--worker'], cwd=R,
                             stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
    r.update(stage='RUNNING_FOCUSED_CHECKS', child_pid=child.pid, child_starttime=start)
    save()
    print(json.dumps({'READY': True, 'pid': os.getpid(), 'child_pid': child.pid, 'starttime': start}), flush=True)
    next_pin = 0
    while child.poll() is None:
        if time.monotonic() >= next_pin:
            frozen()
            next_pin = time.monotonic() + 10
        used = sum(p['rss_bytes'] + p['swap_bytes'] for p in guard.session_members(child.pid))
        m = mem()
        r.update(last_observed=now(), committed_bytes=used, host_available_bytes=m['MemAvailable'])
        r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
        if used > 3 * GIB or m['MemAvailable'] < 8 * GIB or m['SwapFree'] < 10 * GIB or shutil.disk_usage(P).free < 4 * GIB:
            r.update(guard_fired=now())
            save()
            guard.signal_owned_session(child.pid, start, signal.SIGKILL)
            child.wait()
            raise RuntimeError('Owned focused check stopped by resource guard; preserve before recovery')
        save()
        time.sleep(.25)
    rc = child.wait()
assert not guard.session_members(child.pid)
r.update(returncode=rc, worker_finished=now())
save()
assert rc == 0, 'Inspect preserved outputs; no automatic retry'
frozen()
r.update(stage='COMPLETE_FOCUSED_CHECKS_REQUIRES_MANUAL_REVIEW_AND_BROADER_GATES', finished=now())
done = True
save()
print(json.dumps({k: v for k, v in r.items() if k != 'pins'}), flush=True)
