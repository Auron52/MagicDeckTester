"""Prepare original-depth unlimited replays from a completed physical audit.

No engine, source change, quality approval, or output-file write. Default is dry.
"""
import hashlib
import json
from pathlib import Path
import sys

if sys.argv[1:] != ['--prepare']:
    assert not sys.argv[1:]
    print('PREPARED_NOT_RUN: requires completed paired audit; no engine or file write')
    raise SystemExit(0)

P = Path('/workspaces/MagicDeckTester')
report_path = P/'build/scratch/claude-triple-fold/rb/coin-combined-tiebreak-physical-20261215.json'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
report = json.loads(report_path.read_text())
assert report['phase'] == 'tiebreak' and report['physical_complete']
assert report['source'] == '6b63bd916d387fd7efb42ac3a848d19021efab8b'
assert report['paired_games'] == 12000 and report['physical_games'] == 24000
assert not report['gt_accepted'] and not report['generation_ready']
for path, digest in report['evidence_hashes'].items():
    assert sha(Path(path)) == digest, path
assert all(c['actual_depth'] == 5 and c['actual_budget_ms'] == 20 for c in report['cases'])

jobs, pairs = [], set()
for pair in report['worse_pairs']:
    seed, gi = pair['seed'], pair['gi']
    assert (seed, gi) not in pairs
    assert seed in range(1000000, 2200000, 100000) and 0 <= gi < 1000
    assert 1 <= pair['base_win_turn'] <= 8 and pair['delta'] > 0
    pairs.add((seed, gi))
    for arm in ('base', 'leaf'):
        # BatchRunner uses seed+LOCAL index for shuffling, game_index+LOCAL
        # index for the opponent schedule. A one-game chunk must shift both.
        jobs.append(dict(name=f'coinflip~{arm}~unlimited~s{seed}~gi{gi}',
                         deck='decks/Coin Flip/Coin Flip.cod',
                         profile='decks/Coin Flip/Coin Flip.profile.json',
                         seed=seed+gi, game_index=gi, games=1, depth=5,
                         budget_ms=0, max_turns=8, ignore_play_profile=True,
                         weight=0, flags={'MTG_LEAF_GRADE_NOWIN': arm == 'leaf'}))
assert len(jobs) == 2*len(pairs)
print(json.dumps(dict(manifest={'jobs': jobs}, paired_replays=len(pairs),
                      source_audit=str(report_path), source_audit_sha256=sha(report_path),
                      original_depth=5, budget_ms=0, no_abandonment=True,
                      interpretation='Preparation only. Guarded execution and physical recovery review remain required; production aggregate is a separate gate.'), indent=2))
