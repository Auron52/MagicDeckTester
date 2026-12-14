from pathlib import Path
import collections, gzip, hashlib, json, re, tarfile

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
q = root / 'logs/mana-proto-a/bpcomp1057-q1'
base = root / 'logs/mana-proto-a/fresh1049-complete'
manifest = json.loads((q / 'manifest.json').read_text())['jobs']
base_jobs = {j['name']: j for j in json.loads((base / 'manifest.json').read_text())['jobs']}
assert len(manifest) == 880 and all(j == base_jobs[j['name']] for j in manifest)
candidate_binary = s8 / 'bpcomp1057/mtg-bpc1'
if candidate_binary.exists():
    assert hashlib.sha256(candidate_binary.read_bytes()).hexdigest() == '7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0'
lines = (q / 'batch.out').read_text().splitlines()
assert len(lines) == 882 and lines[-1] == '=== BATCH done (880 jobs, 8800 games) ===', (len(lines), lines[-1])
rows = {}
for line in lines:
    m = re.match(r'^(\S+): played=(\d+) .* cpu=(\d+)$', line)
    if m:
        name, games, cpu = m.groups()
        assert name not in rows
        rows[name] = (int(games), int(cpu))
assert len(rows) == len(manifest)
base_rows = {}
for line in (q / 'fresh1049-batch.out').read_text().splitlines():
    m = re.match(r'^(\S+): played=(\d+) .* cpu=(\d+)$', line)
    if m and m.group(1) in rows:
        base_rows[m.group(1)] = (int(m.group(2)), int(m.group(3)))
assert set(base_rows) == set(rows)
baseline = json.loads(gzip.decompress((base / 'all-games.json.gz').read_bytes()))
with tarfile.open(q / 'wins.tar.gz', 'r:gz') as tf:
    win_files = {m.name: tf.extractfile(m).read().decode() for m in tf.getmembers() if m.isfile()}
assert len(win_files) == 1760
candidate = collections.defaultdict(lambda: collections.defaultdict(dict))
job_cpu = collections.defaultdict(float)
base_job_cpu = collections.defaultdict(float)
for j in manifest:
    name = j['name']
    arm, rest = name.split('__', 1)
    deck = rest.rsplit('_fresh_c', 1)[0]
    exp = set(range(j['game_index'], j['game_index'] + j['games']))
    win = {int(a[0]): (int(a[1]), a[2]) for line in win_files['wins/' + name + '.wins'].splitlines() if len(a := line.split()) == 3}
    units = {int(a[0]): int(a[1]) for line in win_files['wins/' + name + '.units'].splitlines() if len(a := line.split()) == 2}
    assert set(win) == set(units) == exp
    assert rows[name][0] == j['games']
    job_cpu[(deck, arm)] += rows[name][1] / 1000
    base_job_cpu[(deck, arm)] += base_rows[name][1] / 1000
    for gi in exp:
        wt, dg = win[gi]
        assert str(gi) in baseline[deck][arm]
        candidate[deck][arm][gi] = {'wt':wt, 'digest':dg, 'units':units[gi]}
score = lambda wt: wt if wt > 0 else 9
by_arm = collections.defaultdict(lambda: collections.Counter())
changed = []
by_deck = {}
for deck, arms in sorted(candidate.items()):
    for arm in ('old', 'trial'):
        counters = collections.Counter()
        for gi, cur in sorted(arms[arm].items()):
            prior = baseline[deck][arm][str(gi)]
            counters['games'] += 1
            counters['old_units'] += prior['units']
            counters['new_units'] += cur['units']
            counters['old_cpu_ns'] += prior['cpu_ns']
            if score(prior['wt']) != score(cur['wt']):
                kind = 'improved' if score(cur['wt']) < score(prior['wt']) else 'worsened'
                changed.append({'deck':deck,'arm':arm,'seed':gi,'kind':kind,'baseline_wt':prior['wt'],'candidate_wt':cur['wt'],'baseline_units':prior['units'],'candidate_units':cur['units']})
                counters[kind] += 1
            elif prior['digest'] != cur['digest']:
                counters['same_score_digest_changed'] += 1
        counters['candidate_cpu_ms'] = round(job_cpu[deck,arm] * 1000)
        counters['baseline_cpu_ms'] = round(base_job_cpu[deck,arm] * 1000)
        by_arm[arm].update(counters)
        by_deck.setdefault(deck,{})[arm] = dict(counters)
    old, trial = arms['old'], arms['trial']
    assert set(old) == set(trial)
    by_deck[deck]['candidate_paired_delta_sum'] = sum(score(trial[gi]['wt']) - score(old[gi]['wt']) for gi in old)
    by_deck[deck]['baseline_paired_delta_sum'] = sum(score(baseline[deck]['trial'][str(gi)]['wt']) - score(baseline[deck]['old'][str(gi)]['wt']) for gi in old)
result = {'status':'COMPLETE','candidate_binary_sha256':'7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0', 'candidate_source_commit':'1a63140c1', 'baseline':'fresh1049 i137, identical 880 jobs', 'decks':by_deck,'by_arm':dict(by_arm),'changed_win_turns':changed}
out = q
out.mkdir(exist_ok=True)
(out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
(out / 'all-games.json.gz').write_bytes(gzip.compress(json.dumps(candidate, separators=(',', ':')).encode(), mtime=0))
print('changed',changed)
for arm in ('old','trial'):
    c=by_arm[arm]; print(arm,dict(c),'unit ratio',c['new_units']/c['old_units'],'cpu ratio',c['candidate_cpu_ms']/c['baseline_cpu_ms'])
print('paired deck sums',[(d,x['baseline_paired_delta_sum'],x['candidate_paired_delta_sum']) for d,x in by_deck.items()])
