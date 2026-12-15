"""Default-valve scalar walk with compact preserved raw protocol and independent rechecks.

Run only under the matching combined-source PGO outer guard; checker code has separate source provenance.
"""
import datetime
import gzip
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys

CHECKER_ROOT, ROOT, ENGINE, OUT = map(Path, sys.argv[1:5])

def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

check = load('coin_scalar_check', CHECKER_ROOT / 'scripts/play_invariants.py')
# Reuse independently corrected checker code with ACTUAL current runtime data.
# _card_db is lazy; importing the module has not populated its cache.
check.ROOT = ROOT
viewer = load('coin_viewer_transport', ROOT / 'test/viewer_protocol_check.py')
assert viewer.INTERACTIVE_REPLAY
check.BIN = ENGINE
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()

def append(path, value):
    with gzip.open(OUT / (path + '.gz'), 'at', compresslevel=1) as output:
        output.write(json.dumps(value) + '\n')

def progress(value):
    temporary = OUT / 'worker-progress.json.tmp'
    temporary.write_text(json.dumps(value) + '\n')
    temporary.replace(OUT / 'worker-progress.json')

def argv(deck, profile, seed, gi, choices, force, extra, max_turns, valve):
    assert force is None and valve is None
    command = [str(ENGINE), str(deck), '--claude-play', '--seed', str(seed),
               '--game-index', str(gi), '--max-turns', str(max_turns),
               '--reveal', str(extra[0]), '--profile', str(profile),
               '--choices', ','.join(map(str, choices))]
    env = dict(os.environ)
    assert all(name not in env for name in ('MTG_VIEWER_PLAN_CAP_POSITIONS',
                                          'MTG_VIEWER_PLAN_CAP_WEIGHTS', 'MTG_VIEWER_PLAN_CAP'))
    return command, env

viewer._replay_argv_env = argv

def stateless(deck, profile, seed, gi, choices, force=None, extra=None,
              max_turns=8, valve=None):
    command, env = argv(deck, profile, seed, gi, choices, force, extra, max_turns, valve)
    result = subprocess.run(viewer.capped(command), env=env, cwd=ROOT,
                            capture_output=True, text=True)
    append('stateless-stderr.jsonl', {'utc': now(), 'seed': seed, 'gi': gi,
                                    'prefix_length': len(choices), 'stderr': result.stderr})
    return result.returncode, result.stdout

viewer.replay = stateless

class PreservedSession(viewer._ReplaySession):
    def close(self):
        if self.errf is not None:
            fd = self.errf.fileno()
            append('interactive-stderr.jsonl', {
                'utc': now(), 'session_key': self.key,
                'stderr': os.pread(fd, os.fstat(fd).st_size, 0).decode('utf-8', 'replace')})
        super().close()

session = PreservedSession()
seen = set()

def invoke(deck, profile, seed, gi, max_turns, reveal, choices):
    key = (deck, profile, seed, gi, max_turns, reveal, tuple(choices))
    mode = 'stateless-independent-recheck' if key in seen else 'interactive-scalar'
    item = {'utc': now(), 'current_seed': seed, 'current_gi': gi,
            'prefix_length': len(choices), 'transport': mode}
    progress(item)
    if key in seen:
        rc, body = stateless(deck, profile, seed, gi, choices,
                             extra=[reveal], max_turns=max_turns)
    else:
        seen.add(key)
        rc, body = session.replay(deck, profile, seed, gi, choices,
                                  extra=[reveal], max_turns=max_turns)
    append('protocol.jsonl', {**item, 'finished': now(), 'choices': choices,
                             'rc': rc, 'stdout': body})
    return rc, body

check.invoke = invoke
results = []
try:
    for base in (7001, 8001):
        for gi in range(4):
            result = check.drive_game(str(ROOT / 'decks/Coin Flip/Coin Flip.cod'),
                                     str(ROOT / 'decks/Coin Flip/Coin Flip.profile.json'),
                                     base + gi, gi, 8, 6)
            session.close()
            results.append(result)
            (OUT / 'worker-results.json').write_text(json.dumps(results, indent=2) + '\n')
            print(json.dumps({'GAME_COMPLETE': result}), flush=True)
            assert not result['flags'], 'Preserve complete failing walk; no auto retry'
finally:
    session.close()
assert len(results) == 8
(OUT / 'transport-stats.json').write_text(json.dumps(dict(viewer._replay_stats)) + '\n')
print(json.dumps({'COMPLETE': True, 'games': 8,
                  'transport_stats': dict(viewer._replay_stats)}), flush=True)
