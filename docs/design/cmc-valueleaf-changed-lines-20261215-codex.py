"""Prepare/review paired traces of every changed shipping game with correct sidecar inputs."""
import hashlib, importlib.util, json, re, sys
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-tiers-20261215'
WORK = ROOT / 'build/scratch/cmc-valueleaf-changed-lines-20261215'
overnight = '--overnight' in sys.argv
if overnight:
    OUT = ROOT / 'logs/CMC_Burn_valueleaf/r3-shipping-overnight-20261215'
    WORK = ROOT / 'build/scratch/cmc-valueleaf-overnight-changed-lines-20261215'
expected_pairs = 192 if overnight else 22
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
read = lambda p: json.loads(p.read_text())

def wins(path):
    return {int(p[0]): (int(p[1]), p[2]) for line in path.read_text().splitlines() if len(p := line.split()) >= 3}

if sys.argv[1] == 'prepare':
    receipt = read(OUT / 'receipt.json')
    expected_stage = 'SCOPED_OVERNIGHT_TERMINATED_REQUIRES_PHYSICAL_AND_QUALITY_REVIEW' if overnight else 'SCOPED_TIERS_TERMINATED_REQUIRES_PHYSICAL_AND_QUALITY_REVIEW'
    assert receipt['stage'] == expected_stage
    assert not receipt.get('guard_fired')
    assert all(sha(Path(p)) == h for p, h in receipt['pins'].items())
    assert not WORK.exists(); WORK.mkdir(parents=True)
    old = WORK / 'old'; old.mkdir()
    for path in (ROOT / 'decks/CMC Burn').iterdir():
        if path.is_file() and path.name != 'CMC Burn.value.json': (old / path.name).symlink_to(path)
    jobs, index = [], []
    for mode in (('overnight',) if overnight else ('smoke', 'regression')):
        manifest = read(ROOT / 'test/logs' / mode / 'manifest.json')
        for job in manifest['jobs']:
            key = job['name']
            if not key.startswith(('cmcburn_', 'cmcburn2hg_')): continue
            a = wins(ROOT / 'test/gt_logs' / (key + '.wins'))
            b = wins(ROOT / 'test/logs' / mode / 'wins' / (key + '.wins'))
            assert set(a) == set(b)
            for gi in sorted(a):
                if a[gi] == b[gi]: continue
                row = {'key': key, 'gi': gi, 'old': a[gi], 'new': b[gi], 'jobs': {}}
                for arm, folder in [('old', old), ('new', ROOT / 'decks/CMC Burn')]:
                    name = key + f'_gi{gi}_{arm}'
                    item = {k: v for k, v in job.items() if k not in ('name', 'deck', 'profile', 'seed', 'game_index', 'games', 'weight')}
                    item.update(name=name, deck=str(folder / 'CMC Burn.cod'), profile=str(folder / 'CMC Burn.profile.json'),
                                seed=job['seed'] + gi - job.get('game_index', 0), game_index=gi, games=1)
                    jobs.append(item); row['jobs'][arm] = name
                index.append(row)
    assert len(index) == expected_pairs and len(jobs) == 2 * expected_pairs
    (WORK / 'manifest.json').write_text(json.dumps({'jobs': jobs}, indent=2) + '\n')
    record = {'source': receipt['trees']['src'], 'binary_sha256': sha(ROOT / 'build/PGO/mtg'),
              'manifest': str(WORK / 'manifest.json'), 'manifest_sha256': sha(WORK / 'manifest.json'),
              'live_value_sha256': sha(ROOT / 'decks/CMC Burn/CMC Burn.value.json'), 'index': index,
              'reason': 'The generic explain baseline binary reads the current live sidecar. This old variant omits it, reproducing the actual pre-leaf policy.'}
    target = OUT / 'changed-lines-index.json'; assert not target.exists()
    target.write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps({'prepared_games': len(index), 'paired_jobs': len(jobs), 'manifest': str(WORK / 'manifest.json')}))
elif sys.argv[1] in ('review', 'review-traces'):
    traced = sys.argv[1] == 'review-traces'
    record = read(OUT / 'changed-lines-index.json')
    assert sha(WORK / 'manifest.json') == record['manifest_sha256']
    assert sha(ROOT / 'build/PGO/mtg') == record['binary_sha256']
    assert sha(ROOT / 'decks/CMC Burn/CMC Burn.value.json') == record['live_value_sha256']
    log = WORK / ('traced-batch.log' if traced else 'batch.log')
    text = log.read_text()
    assert f'=== BATCH done ({2 * expected_pairs} jobs, {2 * expected_pairs} games) ===' in text
    rows = re.findall(r'^([^ :]+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]+) ', text, re.M)
    assert len(rows) == 2 * expected_pairs and all(int(r[1]) == 1 for r in rows)
    for row in record['index']:
        for arm in ('old', 'new'):
            path = WORK / ('traced-wins' if traced else 'wins') / (row['jobs'][arm] + '.wins')
            got = wins(path)
            assert got == {row['gi']: tuple(row[arm])}, (path, got, row[arm])
    details = []
    if traced:
        assert len(list((WORK / 'traces').glob('*.json'))) == 2 * expected_pairs
        for row in record['index']:
            a, b = [read(WORK / 'traces' / (row['jobs'][arm] + f"_gi{row['gi']}.json")) for arm in ('old', 'new')]
            assert a['openingHand'] == b['openingHand'], row['key']
            choices = lambda d: [(m['attempt'], m['kept'], [c['card'] for c in m.get('bottomed', [])]) for m in d['mulliganSequence']]
            assert choices(a) == choices(b), row['key']
            first = next(((x, y) for x, y in zip(a['turns'], b['turns']) if x != y), None)
            details.append({'key': row['key'], 'gi': row['gi'], 'old': row['old'][0], 'new': row['new'][0],
                            'same_opening_and_mulligan': True,
                            'first_difference': None if first is None else {'turn': first[0]['turn'], 'phase': first[0]['phase'],
                                                                         'old_actions': first[0]['actions'], 'new_actions': first[1]['actions']}})
    report = {'paired_games_exact_shipping_and_committed_gt': expected_pairs, 'normal_jobs': 2 * expected_pairs,
              'proper_baseline_verified': True, 'index_sha256': sha(OUT / 'changed-lines-index.json'),
              'batch_log_sha256': sha(log), 'paired_wins_root': str(WORK / ('traced-wins' if traced else 'wins')),
              'traces_recorded': traced, 'details': details,
              'quality_verdict_required': True, 'gt_accepted': False}
    target = OUT / ('changed-traces-reviewed.json' if traced else 'changed-lines-reviewed.json'); assert not target.exists()
    target.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k != 'details'}, indent=2))
else:
    raise SystemExit('choose prepare or review')
