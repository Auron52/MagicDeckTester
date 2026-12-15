"""Deliberately promote the reviewed current-source CMC tiers through canonical scoped accept."""
import datetime, hashlib, json, shutil, subprocess, tarfile
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-tiers-20261215'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
read = lambda p: json.loads(p.read_text())
run = lambda a: subprocess.check_output(a, cwd=ROOT, text=True)
cmc = lambda k: k.startswith(('cmcburn_', 'cmcburn2hg_'))
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
env = lambda p: dict(l.split('=', 1) for l in p.read_text().splitlines() if l and not l.startswith('#') and '=' in l)
review = read(OUT / 'shipping-reviewed.json')
assert review['ready_for_deliberate_gt_acceptance'] and review['all_21_slower_games_recover']
assert review['all_214_changed_games_exact_proper_baseline'] and review['physical_games'] == 14325
assert not run(['git', 'status', '--porcelain', '--', 'src', 'test', 'scripts', 'decks/CMC Burn'])
assert run(['git', 'rev-parse', 'HEAD:src']).strip() == review['source']
target = OUT / 'canonical-promotion.json'; assert not target.exists()
record = {'started': now(), 'stage': 'PRESERVING_BEFORE_ACCEPT', 'review_sha256': sha(OUT / 'shipping-reviewed.json'),
          'source': review['source'], 'head': run(['git', 'rev-parse', 'HEAD']).strip(), 'artifact_landed': False}
save = lambda: target.write_text(json.dumps(record, indent=2) + '\n')
save()
before = env(ROOT / 'test/regression_gt.txt')
hashes = {p.name: sha(p) for p in (ROOT / 'test/gt_logs').glob('*.wins')}
expected = {}
for mode in ('smoke', 'regression', 'overnight'):
    values = env(ROOT / 'test/results' / (mode + '.env'))
    assert all(cmc(k) for k in values)
    expected.update(values)
assert len(expected) == 25
archive = OUT / 'before-leaf-promotion.tar.gz'; assert not archive.exists()
inputs = [ROOT / 'test/regression_gt.txt', ROOT / 'test/job_cost.tsv']
inputs.extend(ROOT / 'test/gt_logs' / (k + '.wins') for k in expected)
for mode in ('smoke', 'regression', 'overnight'):
    inputs.extend([ROOT / 'test/results' / (mode + '.env'), ROOT / f'logs/snapshots/{mode}-baseline.meta'])
with tarfile.open(archive, 'w:gz') as tar:
    for p in inputs:
        if p.exists(): tar.add(p, arcname=str(p.relative_to(ROOT)), recursive=False)
record['before_inputs_sha256'] = sha(archive)
cost_path = ROOT / 'test/job_cost.tsv'; before_cost = cost_path.read_bytes()
assert sha(cost_path) == '9a6588b6d5891bbfc6bcec203a8f26d56721e918d97e9c1d0a11c1591a4e7cbe'
for mode in ('smoke', 'regression', 'overnight'):
    source = ROOT / f'logs/snapshots/{mode}-baseline'
    if source.exists():
        dest = OUT / 'before-leaf-binaries' / (mode + '-baseline')
        run(['bash', '-c', 'set -e; source test/lib/harness.sh; harness_install_bin "$1" "$2"',
             'cmc-leaf-preserve', str(source), str(dest.relative_to(ROOT))])
        assert sha(source) == sha(dest)
note = ('CMC Burn canonical leafless d6/b20/single/relaxed-alpha play policy: '
        'all 25 current-source cases/14325 physical games reviewed; 21 searched slower games all recover at4x/16x, '
        'net +15 turns (d0 0/10000, d3 +10/1725, solo play +4/2100, 2HG +1/500). '
        'All214 changed games exact proper old/no-sidecar and new paired traces, same openings/mulligans. '
        'Smoke units .690x (solo play .561x, 2HG .582x, d3 1.150x); documented cost/quality trade retained. '
        'Learned model DISABLED; no trust depth. All25cases now measured on source25e8bfb96a4b328d3ea800ba13ae843796f99181, '
        'superseding the previous CMC deeper-tier source limit. See docs/design/cmc-burn-valueleaf-adoption-20261215-codex.md.')
record.update(stage='CANONICAL_ACCEPTING_REVIEWED_TRADE', note=note); save()
for mode in ('smoke', 'regression', 'overnight'):
    output = run(['bash', 'test/regression.sh', '--' + mode, '--deck=cmcburn,cmcburn2hg', '--accept-with-regressions=' + note])
    (OUT / ('accept-leaf-' + mode + '.log')).write_text(output)
    print(output, flush=True)
after = env(ROOT / 'test/regression_gt.txt')
assert all(after[k] == v for k, v in expected.items())
assert all(after[k] == v for k, v in before.items() if not cmc(k))
changed = sorted(k for k in before.keys() | after.keys() if before.get(k) != after.get(k))
assert set(changed) == {k for k, v in expected.items() if before.get(k) != v} and len(changed) == 18
for name, value in hashes.items():
    if not cmc(name): assert sha(ROOT / 'test/gt_logs' / name) == value
for k in expected:
    mode = k.split('_')[1]
    assert (ROOT / 'test/gt_logs' / (k + '.wins')).read_bytes() == (ROOT / 'test/logs' / mode / 'wins' / (k + '.wins')).read_bytes()
generated = OUT / 'job_cost.generated-after-leaf-accept.tsv'; assert not generated.exists()
shutil.copyfile(cost_path, generated)
record['job_cost_generated_sha256'] = sha(generated)
cost_path.write_bytes(before_cost)
assert sha(cost_path) == '9a6588b6d5891bbfc6bcec203a8f26d56721e918d97e9c1d0a11c1591a4e7cbe'
record['job_cost_restored_sha256'] = sha(cost_path)
consistency = run(['python3', 'test/check_gt_logs.py'])
(OUT / 'leaf-gt-consistency.log').write_text(consistency)
record.update(stage='CMC_LEAF_SCOPED_CANONICAL_PROMOTION_COMPLETE', finished=now(), changed_keys=changed,
              physical_case_logs_promoted=25, gt_sha256=sha(ROOT / 'test/regression_gt.txt'), consistency=consistency)
save(); print(json.dumps(record, indent=2))
