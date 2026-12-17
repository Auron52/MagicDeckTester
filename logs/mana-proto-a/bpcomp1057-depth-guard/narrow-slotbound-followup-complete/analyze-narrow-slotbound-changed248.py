#!/usr/bin/env python3
"""Compare the candidate on all known changed-turn seeds with archived A and original."""

import hashlib
import io
import json
import tarfile
from collections import Counter
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
ARCHIVE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-reserve-changed248/runs.tar.gz'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-changed248')


def score(turn):
    return turn if turn > 0 else 9


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert hashlib.sha256((OUT / 'manifest.json').read_bytes()).hexdigest() == meta['manifest_sha256']
    with tarfile.open(ARCHIVE, 'r:gz') as tar:
        member = tar.extractfile('bp-wave-reserve-changed248/meta.json')
        assert member is not None
        raw = member.read()
    assert hashlib.sha256(raw).hexdigest() == meta['prior_meta_sha256']
    prior = json.load(io.BytesIO(raw))
    expected = prior['expected']
    jobs = json.loads((OUT / 'manifest.json').read_text())['jobs']
    assert len(jobs) == len(expected) == 248
    rows = []
    for job in jobs:
        name = job['name']
        key = name.replace('candidate__', 'trial__', 1)
        old = expected[key]['old']
        trial = expected[key]['trial']
        seed, wt, digest = (OUT / 'wins' / (name + '.wins')).read_text().split()
        unit_seed, units = (OUT / 'wins' / (name + '.units')).read_text().split()
        assert int(seed) == job['seed'] == int(unit_seed)
        rows.append({'name': name, 'population': expected[key]['population'],
                     'seed': int(seed), 'old': old, 'prior_a': trial,
                     'candidate': {'wt': int(wt), 'digest': digest, 'units': int(units)}})
    changed = [row for row in rows if row['candidate'] != row['prior_a']]
    new_later_a = [row for row in rows if score(row['candidate']['wt']) > score(row['prior_a']['wt'])]
    later_old = [row for row in rows if score(row['candidate']['wt']) > score(row['old']['wt'])]
    earlier_old = [row for row in rows if score(row['candidate']['wt']) < score(row['old']['wt'])]
    fd = (OUT / 'batch.err').read_text().count('[fd-diverge]')
    result = {'status': 'COMPLETE', 'source_tree': meta['source_tree'],
              'binary_sha256': meta['binary_sha256'], 'jobs': len(rows),
              'changed_vs_archived_a': len(changed), 'new_later_vs_archived_a': len(new_later_a),
              'earlier_vs_archived_original': len(earlier_old),
              'later_vs_archived_original': len(later_old), 'fd_reports': fd,
              'new_later_rows': new_later_a, 'later_original_rows': later_old,
              'changed_rows': changed}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: value for key, value in result.items() if not key.endswith('_rows')}, indent=2))
    print('new_later_by_deck', dict(Counter(row['name'].split('__', 1)[1].rsplit('_', 1)[0]
                                            for row in new_later_a)))


if __name__ == '__main__':
    main()
