"""Strict streaming review of NEW default-valve evidence; never edits old attempts."""
import datetime
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
O = P / 'logs/Coin_Flip_generation/combined-default-eight-20261215'
r = json.loads((O / 'receipt.json').read_text())
assert r['stage'] == 'COMPLETE_DEFAULT_8_GAME_WORKER_REQUIRES_STRICT_RAW_REVIEW'
assert r['returncode'] == 0 and not r.get('guard_fired')
assert r['viewer_default_valve_positions'] == 65536
assert r['engine_trees']['src'] == r['runtime_source'] == '6b63bd916d387fd7efb42ac3a848d19021efab8b'
assert r['engine_trees']['test'] == r['runtime_test'] == '72527a521a6ff5bdbd0f5dddda29887d95047acf'
assert r['checker_source'] == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
assert all(sha(Path(p)) == h for p, h in r['pins'].items())
spec = importlib.util.spec_from_file_location('default_coin_checker',
    P / '.claude/worktrees/coin-forward-readiness-codex/scripts/play_invariants.py')
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
games = json.loads((O / 'worker-results.json').read_text())
expected = [(base + gi, gi) for base in (7001, 8001) for gi in range(4)]
assert [(g['seed'], g['gi']) for g in games] == expected and all(not g['flags'] for g in games)
states = {}
for g in games:
    n = g['decisions']
    assert n > 0 and g['result'] is not None
    states[g['seed'], g['gi']] = dict(game=g, decisions=0, terminals=0, samples={}, checked=[],
                                    sample_indices=sorted({0, n // 2, n - 1}))
    assert len(states[g['seed'], g['gi']]['sample_indices']) == 3
last_game = -1
records = 0
with gzip.open(O / 'protocol.jsonl.gz', 'rt') as stream:
    for line in stream:
        row = json.loads(line)
        key = row['current_seed'], row['current_gi']
        assert key in states and row['prefix_length'] == len(row['choices'])
        index = expected.index(key)
        assert index >= last_game
        last_game = index
        state = states[key]
        kind, obj, raw = check.extract(row['stdout'])
        if row['transport'] == 'interactive-scalar':
            assert state['terminals'] == 0 and not state['checked']
            if kind == 'decision':
                assert row['rc'] == 70
                n = state['decisions']
                if n in state['sample_indices']:
                    state['samples'][n] = (row['choices'], raw)
                state['decisions'] += 1
            else:
                assert kind == 'result' and row['rc'] == 0 and obj == state['game']['result']
                state['terminals'] += 1
        else:
            assert row['transport'] == 'stateless-independent-recheck' and state['terminals'] == 1
            assert row['rc'] == 70 and kind == 'decision'
            n = state['sample_indices'][len(state['checked'])]
            choices, original = state['samples'].pop(n)
            assert choices == row['choices'] and original == raw
            state['checked'].append(n)
        records += 1
reviewed = []
for key in expected:
    s = states[key]
    assert s['decisions'] == s['game']['decisions'] and s['terminals'] == 1
    assert s['checked'] == s['sample_indices'] and not s['samples']
    reviewed.append(dict(seed=key[0], gi=key[1], decisions=s['decisions'],
                         independent_raw_prefix_checks=len(s['checked']),
                         advisories=s['game']['advisories'], result=s['game']['result']))
checks = sum(len(s['checked']) for s in states.values())
assert checks == 24
result = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
              engine_trees=r['engine_trees'], checker_source=r['checker_source'],
              checker_test=r['checker_test'], checker_scripts=r['checker_scripts'],
              complete_physical_games=8, independent_raw_prefix_checks=checks,
              decisions=sum(s['decisions'] for s in states.values()), protocol_records=records,
              default_65536_viewer_gate_pass=True, generation_ready=False,
              search_quality_or_artifact_admission_claim=False, games=reviewed,
              protocol_gzip_sha256=sha(O / 'protocol.jsonl.gz'))
target = O / 'strict-reviewed.json'
assert not target.exists()
target.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({k: v for k, v in result.items() if k != 'games'}))
