"""Preserve and inspect the actual R5 terminal; never accept GT or run an engine."""
import datetime
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess

ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
LOG = ROOT / 'logs/CMC_Burn_mullgen'
BANK = LOG / 'r5-canonical-terminal-20261215'
RECEIPT = Path('/workspaces/MagicDeckTester/build/scratch/codex-artifacts-20261214-r5-user-buckets/CMC_Burn/generate/receipt.json')
BINARY = Path('/workspaces/MagicDeckTester/build/scratch/cmc-r5-canonical-terminal-20261215/mtg.run')

def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()

def wins(path, games):
    rows = [line.split() for line in path.read_text().splitlines() if line.strip()]
    assert len(rows) == games
    assert [int(row[0]) for row in rows] == list(range(games)), path
    assert all(len(row) == 3 and re.fullmatch('[0-9a-f]{16}', row[2]) for row in rows)
    return {int(row[0]): (int(row[1]), row[2]) for row in rows}

def score(turn):
    return turn if turn > 0 else 9  # Exact canonical goldfish horizon is eight.

assert not BANK.exists() and not BINARY.exists(), 'Immutable audit attempt'
receipt = json.loads(RECEIPT.read_text())
assert receipt['stage'] == 'CANONICAL_GENERATE_RETURNED_ZERO_REQUIRES_EVIDENCE_REVIEW'
assert receipt['returncode'] == 0 and not receipt.get('guard_fired')
assert receipt['source'] == 'c9aec00fb0c0af967049a904d9ab6256edc08f6b'
assert receipt['test'] == '0d3eef11ffbac83c515f868f3af1ec8789eb1d2a'
assert receipt['expected_K'] == 17 and receipt['actual_nproc'] == 32
for pid, start in ((265185, '74250732'), (265243, '74251106')):
    stat = Path(f'/proc/{pid}/stat')
    if stat.exists():
        fields = stat.read_text().split(') ', 1)[1].split()
        assert fields[19] != start or fields[0] == 'Z'
BANK.mkdir()
for path in (RECEIPT, RECEIPT.parent / 'phase.log', LOG / 'VALIDATION.txt',
             LOG / 'gen.log', LOG / 'regression.log'):
    shutil.copyfile(path, BANK / path.name)
regression = ROOT / 'test/logs/regression'
BINARY.parent.mkdir(parents=True)
shutil.copyfile(regression / 'mtg.run', BINARY)
assert sha(BINARY) == 'bdcd708a26b406decc2b56d05bb268a9baf969fcb6a0add9a059de582668ef06'
shutil.copytree(regression, BANK / 'regression', ignore=shutil.ignore_patterns('mtg.run'))
(BANK / 'regression/mtg.run').symlink_to(BINARY)
assert BINARY.stat().st_dev != ROOT.stat().st_dev, 'Executed binary stays on build volume'

checks = {}
for mode, tags, expected_delta in (('keep', ('static', 'exh'), -.207750),
                                   ('bottom', ('lookahead', 'exhbottom'), -.181750)):
    directory = ROOT / f'logs/keepmodel_exh_{mode}_CMC_Burn_r1'
    snapshot = BANK / f'{mode}-r1'
    shutil.copytree(directory, snapshot)
    pooled = ROOT / f'logs/keepmodel_exh_{mode}_CMC_Burn_POOLED.txt'
    shutil.copyfile(pooled, BANK / pooled.name)
    seeds = (directory / 'EARLY_STOP_SEEDS.txt').read_text().split()
    assert len(seeds) == len(set(seeds)) == 4
    manifest = json.loads((snapshot / 'manifest.json').read_text())['jobs']
    assert len(manifest) == 32 and all(job['games'] == 1000 for job in manifest)
    assert all(job['budget_ms'] == 20 and 'depth' not in job for job in manifest)
    assert all(job['profile'] == 'decks/CMC Burn/CMC Burn.profile.json' for job in manifest)
    batch = (snapshot / 'batch.log').read_text()
    pairs = []
    for seed in seeds:
        averages = []
        for tag in tags:
            job = next(job for job in manifest if job['name'] == f's{seed}@{tag}')
            assert job['exhaustive_bottom'] is (mode == 'bottom' and tag == 'exhbottom')
            assert (job['exhaustive_profile'] == 'none') is (mode == 'keep' and tag == 'static')
            rows = wins(snapshot / 'wins' / f's{seed}@{tag}.wins', 1000)
            average = sum(score(turn) for turn, digest in rows.values()) / 1000
            match = re.search(rf'^s{seed}@{tag}: played=1000 avg=([0-9.]+) ', batch, re.M)
            assert match and abs(float(match[1]) - average) < .000051
            averages.append(average)
        pairs.append({'seed': int(seed), 'A': averages[0], 'B': averages[1],
                      'delta': averages[1] - averages[0]})
    delta = sum(pair['delta'] for pair in pairs) / len(pairs)
    assert abs(delta - expected_delta) < 1e-9 and all(pair['delta'] < 0 for pair in pairs)
    stop = (snapshot / 'EARLY_STOP.txt').read_text().strip()
    assert 'clears t <= -8' in stop and '4 seed pairs' in stop
    if mode == 'bottom':
        assert 'confound=3' in (snapshot / 'REPORT.txt').read_text()
    checks[mode] = {'classification': 'PASS_CANONICAL_STRONG_EVIDENCE_EARLY_STOP',
                    'planned_seeds': 16, 'games_per_seed_per_arm': 1000,
                    'reviewed_pairs': pairs, 'pooled_delta': delta, 'stop': stop}

report = (BANK / 'regression.log').read_text()
assert 'Scenarios: 780 passed, 0 failed, 0 error' in report
assert '0 play-drift, 0 shuffle-dead, 0 board-diverged, 0 enum-gap, 0 mull-drift, 0 contract-fail' in report
assert 'REQUIRE-BEAT: all 2 game(s) strictly beaten' in report
assert 'Result: 0 passed, 5 failed, 0 new' in report
assert '=== VALIDATION PASSED' in (BANK / 'phase.log').read_text()
jobs = json.loads((BANK / 'regression/manifest.json').read_text())['jobs']
assert len(jobs) == 5 and sum(job['games'] for job in jobs) == 1425
cases = []
for job in jobs:
    key, count = job['name'], job['games']
    old = wins(ROOT / 'test/gt_logs' / f'{key}.wins', count)
    new = wins(BANK / 'regression/wins' / f'{key}.wins', count)
    changes = [{'game_index': gi, 'old_turn': old[gi][0], 'new_turn': new[gi][0],
                'old_digest': old[gi][1], 'new_digest': new[gi][1],
                'score_delta': score(new[gi][0]) - score(old[gi][0])}
               for gi in old if old[gi] != new[gi]]
    old_mean = sum(score(turn) for turn, digest in old.values()) / count
    new_mean = sum(score(turn) for turn, digest in new.values()) / count
    assert new_mean < old_mean
    cases.append({'key': key, 'games': count, 'old_mean': old_mean, 'new_mean': new_mean,
                  'mean_delta': new_mean - old_mean,
                  'slower': sum(x['score_delta'] > 0 for x in changes),
                  'faster': sum(x['score_delta'] < 0 for x in changes),
                  'same_score_digest_changed': sum(x['score_delta'] == 0 for x in changes),
                  'changes': changes})
summary = {'observed_at': datetime.datetime.now(datetime.timezone.utc).isoformat(),
           'classification': 'HARD_AB_AND_ARTIFACT_PASS_REGRESSION_EVIDENCE_PRESERVED',
           'generation_receipt_sha256': sha(RECEIPT), 'checks': checks,
           'regression': {'classification': 'FIVE_CHANGED_GT_CASES_REQUIRE_EXPANDED_ADOPTION_AUDIT',
                          'scenarios_passed': 780, 'reference_replay_errors': 0,
                          'suboptimal_refs_beaten': 2, 'games': 1425, 'cases': cases},
           'executed_binary': {'path': str(BINARY), 'sha256': sha(BINARY)},
           'ground_truth_accepted': False, 'adoption_complete': False}
(BANK / 'terminal-audit.json').write_text(json.dumps(summary, indent=2) + '\n')
inventory = {str(path.relative_to(BANK)): sha(path) for path in BANK.rglob('*') if path.is_file()}
(BANK / 'evidence-sha256.json').write_text(json.dumps(inventory, indent=2) + '\n')
print(json.dumps({'bank': str(BANK), 'terminal_audit_sha256': sha(BANK / 'terminal-audit.json'),
                  'generation_receipt_sha256': sha(RECEIPT),
                  'checks': {key: value['pooled_delta'] for key, value in checks.items()},
                  'cases': [{key: value for key, value in case.items() if key != 'changes'}
                            for case in cases]}, indent=2))
