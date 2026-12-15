"""Review six complete R6 games; explicitly not the still-incomplete eight-game gate."""
import datetime
import hashlib
import importlib.util
import json
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/Coin_Flip_generation/r6-runtime-invariants-20261215'
r = json.loads((OUT / 'receipt.json').read_text())
assert r['stage'] == 'FAILED_PRESERVED_NO_AUTO_RETRY' and r['guard_fired']
assert r['committed_bytes'] < 3 * 1024**3 and r['host_available_bytes'] < 8 * 1024**3
for path, digest in r['pins'].items():
    with Path(path).open('rb') as stream:
        assert hashlib.file_digest(stream, 'sha256').hexdigest() == digest, path
spec = importlib.util.spec_from_file_location('coin_partial_checker',
    ROOT / '.claude/worktrees/coin-forward-readiness-codex/scripts/play_invariants.py')
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
games = json.loads((OUT / 'worker-results.json').read_text())
expected = [(7001, 0), (7002, 1), (7003, 2), (7004, 3), (8001, 0), (8002, 1)]
assert [(g['seed'], g['gi']) for g in games] == expected
records = {key: [] for key in expected}
with (OUT / 'protocol.jsonl').open() as stream:
    for line in stream:
        row = json.loads(line)
        key = (row['current_seed'], row['current_gi'])
        if key in records:
            kind, obj, raw = check.extract(row['stdout'])
            records[key].append((row, kind, obj, raw))
reviewed = []
for game in games:
    key = (game['seed'], game['gi'])
    rows = records[key]
    normal = [x for x in rows if x[0]['transport'] == 'interactive-scalar']
    sampled = [x for x in rows if x[0]['transport'] == 'stateless-independent-recheck']
    decisions = [x for x in normal if x[1] == 'decision']
    terminal = [x for x in normal if x[1] == 'result']
    assert not game['flags'] and len(decisions) == game['decisions']
    assert len(normal) == len(decisions) + 1 and len(terminal) == 1
    assert terminal[0][0]['rc'] == 0 and terminal[0][2] == game['result']
    assert all(x[0]['rc'] == 70 for x in decisions)
    samples = [decisions[i] for i in sorted({0, len(decisions)//2, len(decisions)-1})]
    assert len(sampled) == len(samples) == 3
    for actual, original in zip(sampled, samples):
        assert actual[0]['choices'] == original[0]['choices']
        assert actual[0]['rc'] == 70 and actual[1] == 'decision' and actual[3] == original[3]
    reviewed.append({'seed': key[0], 'gi': key[1], 'decisions': len(decisions),
                     'independent_stateless_checks': len(sampled), 'flags': []})
result = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'source': r['source'], 'test': r['test'], 'completed_games': reviewed,
          'complete_physical_games': 6, 'independent_stateless_checks': 18,
          'eight_game_gate_pass': False, 'remaining': [{'seed': 8003, 'gi': 2}, {'seed': 8004, 'gi': 3}],
          'resource_stop_preserved': True}
destination = OUT / 'partial-reviewed.json'
assert not destination.exists()
destination.write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result))
