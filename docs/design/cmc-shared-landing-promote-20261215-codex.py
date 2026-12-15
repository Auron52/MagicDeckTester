"""Promote reviewed CMC-only results through the canonical accept interface.

Run only after terminal full-smoke physical-parity review. Preserves overwritten
ignored inputs and executable images; never runs simulation or invents GT values.
"""
import datetime, hashlib, json, shutil, subprocess, tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
NATIVE = ROOT / '.claude/worktrees/coin-viewer-controls-codex'
BASE = NATIVE / 'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214'
OLD = BASE / 'table-on'
OUT = ROOT / 'logs/CMC_Burn_mullgen/r5-shared-landing-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
is_cmc = lambda k: k.startswith(('cmcburn_', 'cmcburn2hg_'))
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()

def env(path):
    return dict(line.split('=', 1) for line in path.read_text().splitlines()
                if line and not line.startswith('#') and '=' in line)

def run(command):
    return subprocess.check_output(command, cwd=ROOT, text=True)

def install_bin(src, dest):
    run(['bash', '-c', 'set -e; source test/lib/harness.sh; harness_install_bin "$1" "$2"',
         'cmc-reviewed-install', str(src), str(dest)])

review = json.loads((OUT / 'physical-parity-reviewed.json').read_text())
assert review['passed'] and not review['unrelated_mismatches']
assert review['cmc_physical_games_exact'] == 1175
receipt = json.loads((OUT / 'receipt.json').read_text())
assert receipt['stage'] == 'RELEASE_AND_FULL_SMOKE_TERMINATED_REQUIRES_PARITY_AND_GT_REVIEW'
assert not receipt.get('guard_fired')
assert {k: run(['git', 'rev-parse', 'HEAD:' + k]).strip() for k in receipt['trees']} == receipt['trees']
assert not run(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts'])
adopt = json.loads((BASE / 'adoption-reviewed.json').read_text())
assert adopt['all_changed_games_attributed'] and adopt['unexplained'] == 0
assert adopt['physical_games'] == 14325 and adopt['searched_slower'] == 581
assert sha(BASE / 'table-attribution-forward/all-game-review.json') == adopt['all_game_review_sha256']
for name, digest in adopt['artifact_gzip_sha256'].items():
    assert sha(ROOT / 'decks/CMC Burn' / name) == digest
for key, data in review['cmc_cases'].items():
    assert sha(ROOT / f'test/logs/smoke/wins/{key}.wins') == data['wins_sha256']
    assert env(ROOT / 'test/results/smoke.env')[key] == data['fingerprint']

record_path = OUT / 'shared-promotion-reviewed.json'
assert not record_path.exists(), 'Immutable promotion attempt; inspect rather than retry'
record = {'started': now(), 'stage': 'PRESERVING_INPUTS', 'review_sha256': sha(OUT / 'physical-parity-reviewed.json'),
          'measured_native_source': adopt['source'], 'current_smoke_source': receipt['trees']['src'],
          'shared_landing_complete': False, 'value_leaf_complete': False}
save = lambda: record_path.write_text(json.dumps(record, indent=2) + '\n')
save()
before_gt = env(ROOT / 'test/regression_gt.txt')
before_notes = [l for l in (ROOT / 'test/regression_gt.txt').read_text().splitlines() if l.startswith('# accepted-with-regressions')]
before_wins = {p.name: sha(p) for p in (ROOT / 'test/gt_logs').glob('*.wins')}
expected = {}
for tier in ('smoke', 'regression', 'overnight'):
    values = env(OLD / f'final-results/{tier}.env')
    assert all(is_cmc(k) for k in values)
    expected.update(values)
assert len(expected) == 25
assert {k: v for k, v in env(NATIVE / 'test/regression_gt.txt').items() if is_cmc(k)} == expected

archive = OUT / 'before-promotion-inputs.tar.gz'
assert not archive.exists()
inputs = [ROOT / 'test/regression_gt.txt']
inputs.extend(ROOT / f'test/gt_logs/{k}.wins' for k in expected)
for tier in ('smoke', 'regression', 'overnight'):
    inputs.extend([ROOT / f'test/results/{tier}.env', ROOT / f'test/logs/{tier}/mtg.run.meta',
                   ROOT / f'test/logs/{tier}/mtg.run.diff', ROOT / f'logs/snapshots/{tier}-baseline.meta',
                   ROOT / f'logs/snapshots/{tier}-baseline.diff'])
    inputs.extend(ROOT / f'test/logs/{tier}/wins/{k}.wins' for k in expected if f'_{tier}_' in k)
with tarfile.open(archive, 'w:gz') as tar:
    for path in inputs:
        if path.exists(): tar.add(path, arcname=str(path.relative_to(ROOT)), recursive=False)
record['before_inputs_archive_sha256'] = sha(archive)
record['preserved_executable_images'] = {}
for tier in ('smoke', 'regression', 'overnight'):
    for label, src in [('run', ROOT / f'test/logs/{tier}/mtg.run'),
                       ('baseline', ROOT / f'logs/snapshots/{tier}-baseline')]:
        if src.exists():
            dest = Path(f'logs/CMC_Burn_mullgen/r5-shared-landing-20261215/before-binaries/{tier}-{label}')
            install_bin(src, dest)
            assert sha(ROOT / dest) == sha(src)
            record['preserved_executable_images'][str(dest)] = sha(src)
save()

for tier in ('regression', 'overnight'):
    values = env(OLD / f'final-results/{tier}.env')
    for key in values:
        original = OLD / f'tier-evidence/{tier}/wins/{key}.wins'
        assert original.read_bytes() == (NATIVE / f'test/gt_logs/{key}.wins').read_bytes()
        dest = ROOT / f'test/logs/{tier}/wins/{key}.wins'
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(original, dest)
    shutil.copyfile(OLD / f'final-results/{tier}.env', ROOT / f'test/results/{tier}.env')
    native_bin = NATIVE / f'test/logs/{tier}/mtg.run'
    assert sha(native_bin) == 'bdcd708a26b406decc2b56d05bb268a9baf969fcb6a0add9a059de582668ef06'
    install_bin(native_bin, Path(f'test/logs/{tier}/mtg.run'))
    shutil.copyfile(OLD / f'tier-evidence/{tier}/mtg.run.meta', ROOT / f'test/logs/{tier}/mtg.run.meta')
    # A stale dirty-build diff would falsely describe this clean frozen snapshot.
    stale_diff = ROOT / f'test/logs/{tier}/mtg.run.diff'
    if stale_diff.exists():
        assert stale_diff in inputs and archive.exists()
        stale_diff.unlink()

note = ('CMC Burn K17 user bucket merges: all 25 cases improve; all 14325 physical games replayed, '
        '6968 mull-count + 4212 bottom + 212 order-only changes, 0 unexplained; '
        '581 searched slowdowns all changed starting hands (483 mull-count, 98 bottom). '
        'KEEP -0.207750t and confound3 BOTTOM -0.181750t pass. '
        'Regression/overnight measured source c9aec00fb0c0af967049a904d9ab6256edc08f6b; '
        'current 25e8bfb96a4b328d3ea800ba13ae843796f99181 smoke reproduces all 1175 CMC turns/digests exactly; '
        'later Buyback/Anvil/Scepter/Ascension/suspend changes not remeasured in preserved deeper tiers. '
        'See docs/design/cmc-burn-mulligan-adoption-20261215-codex.md and physical-parity-reviewed.json.')
record.update(stage='CANONICAL_ACCEPTING', note=note);save()
for tier in ('smoke', 'regression', 'overnight'):
    log = run(['bash', 'test/regression.sh', '--' + tier, '--deck=cmcburn,cmcburn2hg',
               '--accept-with-regressions=' + note])
    (OUT / f'accept-{tier}.log').write_text(log)
    print(log, flush=True)
check = run(['python3', 'test/check_gt_logs.py'])
(OUT / 'gt-consistency-after-promotion.log').write_text(check)
after_gt = env(ROOT / 'test/regression_gt.txt')
changed = {k for k in before_gt.keys() | after_gt.keys() if before_gt.get(k) != after_gt.get(k)}
assert changed == set(expected), sorted(changed)
assert all(after_gt[k] == v for k, v in expected.items())
assert all(before_gt[k] == after_gt[k] for k in before_gt if not is_cmc(k))
after_text = (ROOT / 'test/regression_gt.txt').read_text()
assert all(note in after_text for note in before_notes), 'Prior binding note lost'
for name, digest in before_wins.items():
    if not is_cmc(name): assert sha(ROOT / 'test/gt_logs' / name) == digest
for key in expected:
    assert (ROOT / f'test/gt_logs/{key}.wins').read_bytes() == (NATIVE / f'test/gt_logs/{key}.wins').read_bytes()
record.update(stage='CMC_ONLY_CANONICAL_PROMOTION_COMPLETE', finished=now(),
              promoted_keys=sorted(changed), gt_consistency=check,
              gt_sha256=sha(ROOT / 'test/regression_gt.txt'),
              tracked_test_diff_sha256=hashlib.sha256(run(['git', 'diff', '--binary', '--', 'test']).encode()).hexdigest())
save();print(json.dumps(record, indent=2))
