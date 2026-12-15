"""Review the actual combined PGO build, without claiming play/generation gates."""
import datetime
import hashlib
import json
from pathlib import Path
import re
import subprocess

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
O = P / 'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
r = json.loads((O / 'receipt.json').read_text())
assert r['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and r['returncode'] == 0
assert not r.get('guard_fired')
assert r['trees']['src'] == '6b63bd916d387fd7efb42ac3a848d19021efab8b'
for key, tree in r['trees'].items():
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:' + key], cwd=R, text=True).strip() == tree
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts'], cwd=R, text=True).strip()
for path, digest in r['pins'].items():
    assert sha(Path(path)) == digest, path
for name, digest in r['training_receipts'].items():
    assert sha(O / name) == digest, name
for name, info in r['binaries'].items():
    assert sha(Path(info['snapshot'])) == sha(R / 'build/PGO' / name) == info['sha256']
    assert Path(info['resolved_build_path']).is_relative_to(P / 'build')
assert (R / 'build/PGO/SRC_TREE').read_text().strip() == r['trees']['src']
assert (O / 'TRAIN_SRC_TREE').read_text().strip() == r['trees']['src']
assert r['trained_decks'] == ['decks/CMC Burn']
assert (R / 'build/PGO/TRAINED_ON').read_text().splitlines() == r['trained_decks']
assert (O / 'TRAIN_ARGS').read_bytes().split(b'\0') == [b'decks/CMC Burn', b'']
jobs = json.loads((O / 'train.manifest.json').read_text())['jobs']
assert len(jobs) == 1 and jobs[0]['games'] == 48 and jobs[0]['ignore_play_profile']
assert jobs[0]['deck'].rsplit('/', 1)[0] == 'decks/CMC Burn'
training = (O / 'train.log').read_text()
assert '=== BATCH done (1 jobs, 48 games) ===' in training
rows = re.findall(r'^(.+?): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) .*? units=(\d+)', training, re.M)
assert len(rows) == 1 and rows[0][0] == jobs[0]['name'] and int(rows[0][1]) == 48
log = (O / 'build.log').read_text()
assert 'PGO+LTO' in log and '>>> done:' in log
assert 'reusing completed profile for current source tree' in log
assert 'pgo 2/3: training' not in log
report = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
              official_build_returncode=0, source=r['trees']['src'], test=r['trees']['test'],
              all_frozen_inputs_and_protected_files_exact=True,
              normal_training_jobs=1, training_games=48, training_rows=rows,
              training_scope='Selected representative CMC compiler training; no Triple/Coin quality inference',
              immutable_binaries_verified=r['binaries'],
              peak_committed_bytes=r['peak_committed_bytes'], ready_for_combined_verification=True,
              build_warnings_preserved=sum('warning:' in line for line in log.splitlines()),
              correctness_or_generation_pass=False)
target = O / 'terminal-reviewed.json'
assert not target.exists()
target.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))
