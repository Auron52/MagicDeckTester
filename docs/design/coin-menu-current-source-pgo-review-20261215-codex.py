"""Read-only terminal provenance/count review of the official e9 PGO build."""
import datetime, hashlib, json, re, subprocess
from pathlib import Path

PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/coin-menu-bound-codex'
OUT = PRIMARY / 'logs/Coin_Flip_generation/menu-current-source-pgo-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
r = json.loads((OUT / 'receipt.json').read_text())
assert r['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and r['returncode'] == 0
assert not r.get('guard_fired')
assert r['trees']['src'] == 'e9c42b3882477bd3afcfa90235f7724f636b6e6b'
for name, expected in r['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + name], cwd=ROOT, text=True).strip() == expected
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts'], cwd=ROOT, text=True).strip()
for path, expected in r['pins'].items():
    assert sha(Path(path)) == expected, path
for name, expected in r['training_receipts'].items():
    assert sha(OUT / name) == expected, name
for name, evidence in r['binaries'].items():
    assert sha(Path(evidence['snapshot'])) == sha(ROOT / 'build/PGO' / name) == evidence['sha256']
    assert Path(evidence['resolved_build_path']).is_relative_to(PRIMARY / 'build')
assert (ROOT / 'build/PGO/SRC_TREE').read_text().strip() == r['trees']['src']
assert (OUT / 'TRAIN_SRC_TREE').read_text().strip() == r['trees']['src']
assert (ROOT / 'build/PGO/TRAINED_ON').read_text().splitlines() == r['trained_decks']
assert (OUT / 'TRAIN_ARGS').read_bytes().split(b'\0') == [s.encode() for s in r['trained_decks']] + [b'']
jobs = json.loads((OUT / 'train.manifest.json').read_text())['jobs']
assert len(jobs) == 3 and sum(j['games'] for j in jobs) == 144
assert {j['deck'].rsplit('/', 1)[0] for j in jobs} == set(r['trained_decks'])
assert all(j['games'] == 48 and j['ignore_play_profile'] for j in jobs)
training = (OUT / 'train.log').read_text()
assert '=== BATCH done (3 jobs, 144 games) ===' in training
rows = re.findall(r'^(.+?): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)', training, re.M)
assert len(rows) == 3 and {row[0] for row in rows} == {j['name'] for j in jobs}
assert all(int(row[1]) == 48 for row in rows)
baseline = PRIMARY / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215'
old = json.loads((baseline / 'receipt.json').read_text())
assert old['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO'
assert old['trees']['src'] == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
for name in ('train.manifest.json', 'train.log'):
    assert sha(baseline / name) == old['training_receipts'][name]
assert json.loads((baseline / 'train.manifest.json').read_text())['jobs'] == jobs
old_rows = re.findall(r'^(.+?): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)',
                      (baseline / 'train.log').read_text(), re.M)
assert sorted(rows) == sorted(old_rows), 'Matching training inputs must retain autonomous fingerprints'
log = (OUT / 'build.log').read_text()
assert 'PGO+LTO' in log and '>>> done:' in log
report = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'official_build_returncode': 0, 'source': r['trees']['src'], 'test': r['trees']['test'],
          'all_frozen_inputs_and_protected_files_exact': True, 'normal_training_jobs': 3,
          'training_games': 144, 'training_evidence': 'Canonical aggregate job counts/digests; no per-game dump requested',
          'training_rows': rows, 'immutable_binaries_verified': r['binaries'],
          'baseline_source': old['trees']['src'], 'training_144_game_fingerprints_match_source82': True,
          'build_warnings_preserved': sum('warning:' in line for line in log.splitlines()),
          'peak_committed_bytes': r['peak_committed_bytes'], 'ready_for_coin_verification': True,
          'coin_correctness_or_generation_pass': False}
p = OUT / 'terminal-reviewed.json'
assert not p.exists()
p.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
