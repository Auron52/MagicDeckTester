"""Resume the source82 production comparison with one verified complete job, never partial rows."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys

P = Path('/workspaces/MagicDeckTester')
O = Path(sys.argv[1])
spec = importlib.util.spec_from_file_location('canonical_leaf', P / 'scripts/leaf_tiebreak_check.py')
canonical = importlib.util.module_from_spec(spec)
spec.loader.exec_module(canonical)
old_manifest = P / 'logs/leaf_tiebreak/coinflip-current-r6-20261215.json'
old_raw = old_manifest.with_suffix('.out')
review = json.loads((P / 'build/scratch/codex-coin-menu-bound/recovery-review-20261215/old-complete-job-reviewed.json').read_text())
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
assert sha(old_manifest) == review['old_manifest_sha256'] and sha(old_raw) == review['old_raw_sha256']
seeds = [canonical.SEED_BASE + i * canonical.SEED_SPACING for i in range(12)]
canonical.build_manifest([('Coin Flip', 'decks/Coin Flip/Coin Flip.cod',
                           'decks/Coin Flip/Coin Flip.profile.json')], 1000,
                          str(O / 'canonical-manifest.json'), seeds, (canonical.PLAY_CELL,))
all_jobs = json.loads((O / 'canonical-manifest.json').read_text())['jobs']
assert all_jobs == json.loads(old_manifest.read_text())['jobs'] and len(all_jobs) == 24
reused = review['job']['name']
assert all_jobs[0] == review['job']
ordered = sorted((j for j in all_jobs if j['name'] != reused),
                 key=lambda j: (j['seed'], j['flags']['MTG_LEAF_GRADE_NOWIN']))
assert len(ordered) == 23 and sum(j['games'] for j in ordered) == 23000
(O / 'manifest.json').write_text(json.dumps(dict(jobs=ordered), indent=2) + '\n')
env = {k: v for k, v in os.environ.items()
       if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_'))
       and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
env.update(MTG_RSS_CAP_GB='14', MTG_DUMP_WINS='1', MTG_DUMP_UNITS='1',
           MTG_HEURISTIC_DEFAULTS_FILE=str(O / 'heuristic_defaults.env'))
binary = P / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/mtg'
journals = O / 'journals'
journals.mkdir()
with (O / 'batch.out').open('w') as stdout, (O / 'batch.err').open('w') as stderr:
    rc = subprocess.call([str(binary), '--batch', str(O / 'manifest.json'), '--threads', '0',
                          '--game-log-dir', str(journals), '--resume'],
                         cwd=P, env=env, stdout=stdout, stderr=stderr)
assert rc == 0
assert not list(journals.glob('*.abandoned'))
stdout = (O / 'batch.out').read_text()
assert '=== BATCH done (23 jobs, 23000 games) ===' in stdout
footers = re.findall(r'^(.+?): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+).*? units=(\d+)', stdout, re.M)
assert len(footers) == 23
by_name = {f[0]: f for f in footers}
assert set(by_name) == {j['name'] for j in ordered}
spec = importlib.util.spec_from_file_location('fold_gt', P / 'test/check_gt_logs.py')
gt = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gt)
for j in ordered:
    name = j['name']
    rows = [s.split() for s in (journals / (name + '.wins')).read_text().splitlines()
            if s.strip() and not s.startswith('#')]
    units = [s.split() for s in (journals / (name + '.units')).read_text().splitlines() if s.strip()]
    assert len(rows) == len(units) == 1000
    assert [int(s[0]) for s in rows] == [int(s[0]) for s in units] == list(range(1000))
    assert all(int(s[1]) == -1 or 1 <= int(s[1]) <= 8 for s in rows)
    f = by_name[name]
    assert int(f[1]) == 1000
    assert abs(sum(int(s[1]) if int(s[1]) > 0 else 9 for s in rows) / 1000 - float(f[2])) <= 5e-5
    assert f'{gt.fold([int(s[2], 16) for s in rows]):016x}' == f[3]
    assert sum(int(s[1]) for s in units) == int(f[4])
    raw = [tuple(map(int, m)) for m in re.findall(
        r'\[win\] job=' + re.escape(name) + r' gi=(\d+) wt=(-?\d+)', stdout)]
    assert len(raw) == 1000 and dict(raw) == {int(s[0]): int(s[1]) for s in rows}
combined = O / 'combined-turn-metric.out'
with combined.open('w') as result, old_raw.open() as previous:
    for line in previous:
        if '[win] job=' + reused + ' ' in line:
            result.write(line)
    result.write(stdout)
res = canonical.parse(str(combined))
assert len(res) == 24 and all(len(x) == 1000 for x in res.values())
net, worse, better, paired = canonical.compare(res, 'Coin Flip', seeds, (canonical.PLAY_CELL,))
assert paired == 12000
canonical.report(res, 'Coin Flip', seeds, 1000, 12, (canonical.PLAY_CELL,))
(O / 'paired-reviewed.json').write_text(json.dumps(dict(
    engine_source='82fe9c4cabdb79991b4363ecc66f38fd036751fb', physical_games=24000,
    new_physical_games=23000, reused_complete_games=1000, paired_games=paired,
    net_turns=net, worse=worse, better=better, changed=worse + better,
    min_changed=canonical.MIN_CHANGED, generation_ready=False,
    scope='Same-source82 frozen production A/B; e9 viewer source has separate autonomous parity evidence. No source relabeling.'), indent=2) + '\n')
