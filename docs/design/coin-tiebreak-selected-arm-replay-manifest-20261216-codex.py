"""Prepare recovery replays in the direction of the policy being considered.

No engine, source change, quality approval, or output-file write. Default is dry.
The completed physical report and all its evidence must already be reviewed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

parser = argparse.ArgumentParser()
parser.add_argument('--prepare', action='store_true')
parser.add_argument('--candidate', choices=('base', 'leaf'))
args = parser.parse_args()
if not args.prepare:
    assert args.candidate is None
    print('PREPARED_NOT_RUN: needs completed paired audit and explicit candidate; no engine or file write')
    raise SystemExit(0)
assert args.candidate is not None, 'Choose the candidate after the production verdict'

P = Path('/workspaces/MagicDeckTester')
report_path = P / 'build/scratch/claude-triple-fold/rb/coin-combined-tiebreak-physical-20261215.json'
raw_path = P / 'logs/Coin_Flip_generation/combined-tiebreak-memory-r2-20261215/batch.out'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
report_bytes = report_path.read_bytes()
report_sha256 = hashlib.sha256(report_bytes).hexdigest()
report = json.loads(report_bytes)
assert report['phase'] == 'tiebreak' and report['physical_complete']
assert report['source'] == '6b63bd916d387fd7efb42ac3a848d19021efab8b'
assert report['paired_games'] == 12000 and report['physical_games'] == 24000
assert not report['gt_accepted'] and not report['generation_ready']
assert all(c['actual_depth'] == 5 and c['actual_budget_ms'] == 20 for c in report['cases'])
for path, digest in report['evidence_hashes'].items():
    assert sha(Path(path)) == digest, path
raw = raw_path.read_bytes()
assert hashlib.sha256(raw).hexdigest() == report['evidence_hashes'][str(raw_path)]

seeds = range(1000000, 2200000, 100000)
names = {f'Coin Flip~{arm}~play~s{seed}' for arm in ('base', 'leaf') for seed in seeds}
wins = {name: {} for name in names}
pattern = re.compile(r'\[win\] job=(.+?) gi=(\d+) wt=(-?\d+)(?=\s|\[|$)')
for line in raw.decode().splitlines():
    matches = list(pattern.finditer(line))
    assert line.count('[win]') == len(matches), line
    for match in matches:
        tail = line[match.end():].lstrip()
        assert not tail or tail.startswith('['), line
        name, gi, wt = match[1], int(match[2]), int(match[3])
        assert name in wins and gi not in wins[name]
        assert wt == -1 or 1 <= wt <= 8
        wins[name][gi] = wt
assert all(set(values) == set(range(1000)) for values in wins.values())

score = lambda wt: 9 if wt == -1 else wt
blocks, leaf_worse, selected_worse = [], [], []
for seed in seeds:
    base = wins[f'Coin Flip~base~play~s{seed}']
    leaf = wins[f'Coin Flip~leaf~play~s{seed}']
    deltas = [score(leaf[gi]) - score(base[gi]) for gi in range(1000)]
    blocks.append(dict(seed=seed, games=1000, net_turns=sum(deltas),
                       worse=sum(d > 0 for d in deltas), better=sum(d < 0 for d in deltas)))
    for gi, delta in enumerate(deltas):
        pair = dict(seed=seed, gi=gi, base_win_turn=base[gi], leaf_win_turn=leaf[gi], delta=delta)
        if delta > 0:
            leaf_worse.append(pair)
        candidate_delta = delta if args.candidate == 'leaf' else -delta
        if candidate_delta > 0:
            prior_wt = base[gi] if args.candidate == 'leaf' else leaf[gi]
            assert 1 <= prior_wt <= 8
            selected_worse.append(dict(**pair, candidate_delta=candidate_delta))
assert blocks == report['blocks'] and leaf_worse == report['worse_pairs']
assert sum(b['net_turns'] for b in blocks) == report['net_turns']
assert sum(b['worse'] + b['better'] for b in blocks) == report['changed_pairs']
assert [sum(b['net_turns'] for b in blocks[i:i + 6]) for i in (0, 6)] == report['half_net_turns']

jobs = []
for pair in selected_worse:
    seed, gi = pair['seed'], pair['gi']
    for arm in ('base', 'leaf'):
        # Shuffling uses seed+LOCAL index; the opponent uses game_index+LOCAL.
        # Shift both for an exact one-game chunk. Neither arm abandons search.
        jobs.append(dict(name=f'coinflip~{arm}~unlimited~s{seed}~gi{gi}',
                         deck='decks/Coin Flip/Coin Flip.cod',
                         profile='decks/Coin Flip/Coin Flip.profile.json',
                         seed=seed + gi, game_index=gi, games=1, depth=5,
                         budget_ms=0, max_turns=8, ignore_play_profile=True,
                         weight=0, flags={'MTG_LEAF_GRADE_NOWIN': arm == 'leaf'}))
assert len(jobs) == 2 * len(selected_worse)
assert sha(report_path) == report_sha256, 'Physical report changed during preparation'
print(json.dumps(dict(manifest={'jobs': jobs}, candidate_arm=args.candidate,
                      prior_arm='base' if args.candidate == 'leaf' else 'leaf',
                      regressed_pairs=selected_worse, paired_replays=len(selected_worse),
                      source_audit=str(report_path), source_audit_sha256=report_sha256,
                      original_depth=5, budget_ms=0, no_abandonment=True,
                      interpretation='Preparation only. Root production verdict, guarded execution, and physical recovery review remain required.'), indent=2))
