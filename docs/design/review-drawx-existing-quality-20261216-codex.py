"""Read actual 316-job outcomes against preserved40db and committed GT; never accept."""
import datetime, hashlib, json, subprocess
from collections import defaultdict
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
O = R / 'drawx-existing-smoke-coin-quality-47f5d05d7dcb'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
r = json.loads((O / 'receipt.json').read_text())
assert r['stage'] == 'COMPLETE_REQUIRES_PER_GAME_REVIEW' and r['returncode'] == 0
assert r['source'] == '47f5d05d7dcb7cb2f8bab50c31ce3bdff473d6e2'
assert all(sha(Path(p)) == value for p, value in r['pins'].items())
for pid, tick in ((r['pid'], None), (r['child_pid'], r['child_starttime'])):
    p = Path(f'/proc/{pid}/stat')
    if p.exists():
        fields = p.read_text().split(') ', 1)[1].split()
        assert fields[0] == 'Z' or (tick is not None and fields[19] != tick), 'Actual process still live'
W = P / '.claude/worktrees/coin-drawx-float-fix-20261216-codex'
for key in ('src', 'test'):
    actual = subprocess.check_output(['git', 'rev-parse', 'HEAD:' + key], cwd=W, text=True).strip()
    assert actual == r['source' if key == 'src' else 'test']
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'test'], cwd=W, text=True).strip()
jobs = json.loads((O / 'manifest.json').read_text())['jobs']
baseline = json.loads((O / 'baseline-map.json').read_text())
assert len(jobs) == 316 and len(baseline) == 316
assert len(list((O / 'wins').glob('*.wins'))) == 316
assert '=== BATCH done (316 jobs,' in (O / 'run.stdout').read_text()

def rows(path, games):
    out = {}
    for line in path.read_text().splitlines():
        parts = line.split()
        assert len(parts) in (2, 3), (path, line)
        gi, turn = map(int, parts[:2])
        assert 0 <= gi < games and gi not in out and (turn == -1 or turn > 0)
        digest = parts[2] if len(parts) == 3 else None
        if digest is not None:
            assert len(digest) == 16 and int(digest, 16) >= 0
        out[gi] = (turn, digest)
    return out

comparisons = {}
output_pins = {str(O / name): sha(O / name) for name in
               ('receipt.json', 'manifest.json', 'baseline-map.json', 'run.stdout', 'run.stderr')}
for label, field, hash_field in (('preserved40db', 'path', 'sha256'),
                               ('committed_gt', 'ground_truth', 'ground_truth_sha256')):
    by_deck = defaultdict(lambda: dict(paired_games=0, net_turns=0, slower_games=0,
                                       faster_games=0, equal_turn_digest_changes=0))
    changed, coverage = [], []
    identical_files = 0
    for j in jobs:
        name = j['name']
        old_path = Path(baseline[name][field])
        assert sha(old_path) == baseline[name][hash_field]
        assert r['pins'][str(old_path)] == baseline[name][hash_field]
        new_path = O / 'wins' / (name + '.wins')
        output_pins[str(new_path)] = sha(new_path)
        identical_files += sha(old_path) == sha(new_path)
        old, new = rows(old_path, j['games']), rows(new_path, j['games'])
        if set(old) != set(new) or len(new) != j['games']:
            coverage.append(dict(key=name, requested=j['games'], old_count=len(old),
                                 new_count=len(new), new_indices=sorted(new.keys() - old.keys()),
                                 missing_indices=sorted(old.keys() - new.keys()),
                                 abandon_units=j.get('abandon_units')))
        deck, mode, depth_key, _ = name.rsplit('_', 3)
        assert mode in ('smoke', 'regression')
        row_depth = int(depth_key.removeprefix('d'))
        # Play rows deliberately omit depth so the attached profile selects it.
        # The key retains their nominal d5 row; all such rows are searched.
        assert j.get('depth', row_depth) == row_depth
        assert 'depth' in j or row_depth == 5
        lane = 'searched' if row_depth > 0 else 'd0'
        stats = by_deck[deck + ':' + lane]
        loss = j.get('max_turns', 8) + 1
        for gi in sorted(old.keys() & new.keys()):
            ot, od = old[gi]; nt, nd = new[gi]
            delta = (nt if nt > 0 else loss) - (ot if ot > 0 else loss)
            digest_changed = od is not None and nd != od
            stats['paired_games'] += 1
            stats['net_turns'] += delta
            stats['slower_games'] += delta > 0
            stats['faster_games'] += delta < 0
            stats['equal_turn_digest_changes'] += delta == 0 and digest_changed
            if ot != nt or digest_changed:
                changed.append(dict(key=name, game_index=gi, seed=j['seed'] + gi,
                                    depth=row_depth, budget_ms=j.get('budget_ms'),
                                    old_turn=ot, new_turn=nt, delta=delta,
                                    old_digest=od, new_digest=nd))
    comparisons[label] = dict(identical_wins_files=identical_files,
                             by_deck=dict(sorted(by_deck.items())), coverage=coverage,
                             changed=changed,
                             searched_slower=[x for x in changed if x['depth'] > 0 and x['delta'] > 0])

out = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
           result='ACTUAL_316_EXISTING_JOBS_PER_GAME_REVIEW', source=r['source'], test=r['test'],
           all_input_pins_verified=True, actual_processes_terminal=True,
           jobs=316, coin_jobs=r['coin_jobs'], coin_games=r['coin_games'],
           comparisons=comparisons, output_sha256=output_pins,
           no_new_cohort=True, canonical_harness_run=False,
           scenario_or_reference_verification_claimed=False, accepted=False, adopted=False)
dest = O / 'terminal-reviewed.json'
assert not dest.exists(), 'Preserve independent review'
dest.write_text(json.dumps(out, indent=2) + '\n')
print(json.dumps(dict(path=str(dest), sha256=sha(dest), source=out['source'],
    comparisons={k: dict(identical_wins_files=v['identical_wins_files'],
                         by_deck={d:s for d,s in v['by_deck'].items() if any(s[x] for x in
                                  ('net_turns','slower_games','faster_games','equal_turn_digest_changes'))},
                         coverage=v['coverage'], changed_games=len(v['changed']),
                         searched_slower=v['searched_slower']) for k,v in comparisons.items()}), indent=2))
