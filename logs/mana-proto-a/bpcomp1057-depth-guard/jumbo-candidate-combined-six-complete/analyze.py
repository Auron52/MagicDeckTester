from collections import Counter, defaultdict
from pathlib import Path
import json
import tarfile

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
review = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
base = review / 'logs/mana-proto-a/bpcomp1057-depth-guard'
run = root / 'build/scratch/mana-proto-a/candidate-combined/jumbo-six'
mapping = json.loads((run / 'map.json').read_text())
assert len(mapping) == 600

def rows(text, kind):
    out = {}
    for line in text.splitlines():
        vals = line.split()
        assert len(vals) == (3 if kind == 'wins' else 2), line
        key = int(vals[0])
        assert key not in out
        out[key] = tuple(vals[1:]) if kind == 'wins' else int(vals[1])
    return out

def archived(tar, name, kind):
    members = [m for m in tar.getmembers() if m.name.endswith('/' + name + '.' + kind) or m.name == name + '.' + kind]
    assert len(members) == 1, (name, kind, members)
    return rows(tar.extractfile(members[0]).read().decode(), kind)

by_pop = defaultdict(list)
for item in mapping:
    by_pop[item['published_population']].append(item)
all_counts = Counter()
reports = []
for pop, items in by_pop.items():
    assert len(items) == 100
    counts = Counter()
    changes = []
    seen = set()
    with tarfile.open(base / pop / 'wins.tar.gz', 'r:gz') as tar:
        for item in items:
            old_name = item['published_job'].replace('trial__', 'old__', 1)
            old_w = archived(tar, old_name, 'wins')
            old_u = archived(tar, old_name, 'units')
            prior_w = archived(tar, item['published_job'], 'wins')
            prior_u = archived(tar, item['published_job'], 'units')
            new_w = rows((run / 'wins' / (item['name'] + '.wins')).read_text(), 'wins')
            new_u = rows((run / 'wins' / (item['name'] + '.units')).read_text(), 'units')
            assert set(old_w) == set(old_u) == set(prior_w) == set(prior_u) == set(new_w) == set(new_u)
            assert len(new_w) == 10 and not seen.intersection(new_w)
            seen.update(new_w)
            for seed in new_w:
                old_turn, old_digest = old_w[seed]
                prior_turn, prior_digest = prior_w[seed]
                new_turn, new_digest = new_w[seed]
                score = lambda t: int(t) if int(t) > 0 else 9
                counts['old_score'] += score(old_turn)
                counts['prior_a_score'] += score(prior_turn)
                counts['new_a_score'] += score(new_turn)
                counts['new_a_earlier'] += score(new_turn) < score(old_turn)
                counts['new_a_later'] += score(new_turn) > score(old_turn)
                counts['source_win_changes'] += new_turn != prior_turn
                counts['source_digest_changes'] += new_digest != prior_digest
                counts['source_unit_changes'] += new_u[seed] != prior_u[seed]
                counts['original_unit_sum'] += old_u[seed]
                counts['prior_a_unit_sum'] += prior_u[seed]
                counts['new_a_unit_sum'] += new_u[seed]
                if new_turn != prior_turn or new_digest != prior_digest:
                    changes.append(dict(seed=seed, old_turn=old_turn, prior_a_turn=prior_turn,
                                        new_a_turn=new_turn, prior_a_digest=prior_digest,
                                        new_a_digest=new_digest, prior_a_units=prior_u[seed],
                                        new_a_units=new_u[seed]))
    assert len(seen) == 1000
    counts['prior_net'] = counts['prior_a_score'] - counts['old_score']
    counts['new_net'] = counts['new_a_score'] - counts['old_score']
    all_counts.update(counts)
    reports.append(dict(population=pop, counts=dict(counts), changes=changes))
assert len(reports) == 6
all_counts['prior_net'] = all_counts['prior_a_score'] - all_counts['old_score']
all_counts['new_net'] = all_counts['new_a_score'] - all_counts['old_score']
out = dict(status='COMPLETE', populations=reports, total=dict(all_counts))
(run / 'result.json').write_text(json.dumps(out, indent=2) + '\n')
print(json.dumps(out['total'], indent=2))
for r in reports:
    print(r['population'], r['counts']['prior_net'], r['counts']['new_net'],
          [(x['seed'], x['prior_a_turn'], x['new_a_turn']) for x in r['changes'] if x['prior_a_turn'] != x['new_a_turn']])
