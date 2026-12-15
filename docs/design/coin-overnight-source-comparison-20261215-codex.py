"""Read preserved source82 Coin outcomes; optionally compare reviewed source6b.

No engine, extraction, GT edit, or adoption. Default invocation is dry.
"""
import datetime
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tarfile

assert sys.argv[1:] in ([], ['--review-old'], ['--compare'])
if not sys.argv[1:]:
    print('PREPARED_NOT_RUN: read-only source82 overnight comparison, no engine or GT change')
    raise SystemExit(0)
PRIMARY = Path('/workspaces/MagicDeckTester')
ROOT = PRIMARY / '.claude/worktrees/triple-viewer-readiness-codex'
OLD = PRIMARY / 'logs/Coin_Flip_generation/r6-overnight-20261215'
NEW = PRIMARY / 'logs/Coin_Flip_generation/combined-overnight-20261215'
READER = Path(__file__).with_name('combined-coin-physical-review-20261215-codex.py')
SOURCE82 = '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
SOURCE6B = '6b63bd916d387fd7efb42ac3a848d19021efab8b'
IMAGE82 = 'b1dd92c0ff65aec518c5fc89b4334b5552ecbba5dfdaa7fcd7203e90cbe2b16d'


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def physical(body, games):
    result = {}
    for line in body.splitlines():
        assert line.strip(), 'Unexpected empty physical record'
        match = re.fullmatch(r'(\d+)\s+(-?\d+)\s+([0-9a-f]{16})', line)
        assert match, line
        gi, wt = int(match[1]), int(match[2])
        assert gi not in result and (wt == -1 or 1 <= wt <= 8), line
        result[gi] = (wt, match[3])
    assert set(result) == set(range(games))
    return result


def fold(records):
    value = 1469598103934665603
    for gi in range(len(records)):
        digest = int(records[gi][1], 16)
        for byte in range(8):
            value = ((value ^ ((digest >> (8 * byte)) & 255)) * 1099511628211) & ((1 << 64) - 1)
    return f'{value:016x}'


score = lambda wt: wt if wt > 0 else 9
receipt = json.loads((OLD / 'receipt.json').read_text())
review = json.loads((OLD / 'physical-reviewed.json').read_text())
assert receipt['stage'] == 'CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW'
assert receipt['returncode'] == 0 and not receipt.get('guard_fired')
assert receipt['trees']['src'] == review['source'] == SOURCE82
assert receipt['command'] == ['bash', 'test/regression.sh', '--overnight', '--deck=coinflip,coinflip2hg']
assert review['physical_games'] == 9237 and review['normal_jobs'] == 13
assert review['actual_tier_binary_sha256'] == IMAGE82 and review['verified_current_pgo_image'] is True
assert not receipt['gt_accepted'] and not receipt['generation_ready']
# Recheck the preserved input chain instead of treating an old review as proof.
for name, digest in receipt['pins'].items():
    assert sha(Path(name)) == digest, name
image = PRIMARY / 'logs/Coin_Flip_generation/r6-current-source-pgo-20261215/mtg'
snapshot = PRIMARY / 'test/logs/overnight/mtg.run'
assert sha(image) == sha(snapshot) == IMAGE82
old_deck = PRIMARY / 'decks/Coin Flip/Coin Flip.cod'
new_deck = ROOT / 'decks/Coin Flip/Coin Flip.cod'
# The committed list is the same; PRIMARY retains its existing CRLF bytes.
assert old_deck.read_bytes().replace(b'\r\n', b'\n') == new_deck.read_bytes()
assert sha(ROOT / 'decks/Coin Flip/Coin Flip.profile.json') == sha(PRIMARY / 'decks/Coin Flip/Coin Flip.profile.json')
archive = OLD / 'tier-evidence.tar.gz'
assert sha(archive) == receipt['tier_archive_sha256'] == '1c89021d4cb41d0af0dd903e9d87014268462536fa1304721f8ef6abb9f12ae4'
members = {}
matrix = PRIMARY / 'test/regression_cases.sh'
block = matrix.read_text().split('OVERNIGHT_CASES=(', 1)[1].split('\n)', 1)[0]
expected = {}
for spec in re.findall(r'^\s*"(coinflip\s+[^"\n]+)"', block, re.M):
    deck, depth, seed, games, budget = spec.split()
    key = f'{deck}_overnight_d{depth}_s{seed}'
    assert key not in expected
    expected[key] = tuple(map(int, (depth, seed, games, budget)))
assert len(expected) == 13 and sum(e[2] for e in expected.values()) == 9237
with tarfile.open(archive) as tar:
    def body(name):
        matches = [m for m in tar.getmembers() if m.name == name]
        assert len(matches) == 1 and matches[0].isfile(), name
        data = tar.extractfile(matches[0]).read()
        members[name] = hashlib.sha256(data).hexdigest()
        return data.decode()

    jobs = json.loads(body('overnight/manifest.json'))['jobs']
    assert len(jobs) == 13 and sum(j['games'] for j in jobs) == 9237
    assert len({j['name'] for j in jobs}) == 13 and {j['name'] for j in jobs} == set(expected)
    stderr = body('overnight/batch.err')
    routes = re.findall(r'^\[play\] (\S+) depth=(\d+) budget=(\d+)ms source=(\S+) provider=(\S+)$', stderr, re.M)
    assert len(routes) == 13 and {r[0] for r in routes} == set(expected)
    route_map = {r[0]: r for r in routes}
    log = body('overnight/batch.log')
    assert log.splitlines()[-1] == '=== BATCH done (13 jobs, 9237 games) ==='
    rows = re.findall(r'^(coinflip_\S+): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]{16}) ms=\d+ units=(\d+) cpu=\d+ free_avg=[0-9.]+ extra_avg=[0-9.]+$', log, re.M)
    assert len(rows) == 13 and {r[0] for r in rows} == {j['name'] for j in jobs}
    rowmap = {r[0]: r for r in rows}
    env = {}
    for line in (OLD / 'overnight.env').read_text().splitlines():
        key, value = line.split('=', 1)
        assert key not in env, key
        env[key] = value
    assert set(env) == set(rowmap)
    old = {}
    for job in jobs:
        key = job['name']
        depth, seed, games, budget = expected[key]
        assert type(job['games']) is int and job['games'] == games
        assert type(job['seed']) is int and job['seed'] == seed
        assert type(job['budget_ms']) is int and job['budget_ms'] == budget
        semantics = {'name', 'deck', 'profile', 'games', 'seed', 'budget_ms', 'weight'}
        if depth != 5:
            semantics.update(('depth', 'ignore_play_profile'))
            assert type(job['depth']) is int and job['depth'] == depth
            assert job['ignore_play_profile'] is True
        if depth > 0 and budget == 0:
            semantics.add('abandon_units')
            assert type(job['abandon_units']) is int and job['abandon_units'] == 2000000
        assert set(job) == semantics
        assert type(job['weight']) is int and job['weight'] == int(depth > 0 and budget == 0)
        route = route_map[key]
        assert (int(route[1]), int(route[2])) == (depth, budget) and route[4] == 'CoinFlip'
        assert route[3] == ('default(depth)+cli(budget)' if depth == 5 else 'cli(--ignore-play-profile)')
        assert job['deck'] == 'decks/Coin Flip/Coin Flip.cod'
        assert job['profile'] == 'decks/Coin Flip/Coin Flip.profile.json'
        records = physical(body(f'overnight/wins/{key}.wins'), job['games'])
        average = sum(score(r[0]) for r in records.values()) / len(records)
        row = rowmap[key]
        assert int(row[1]) == len(records) and abs(float(row[2]) - average) <= 5e-5
        assert row[3] == fold(records)
        env_avg, env_digest = env[key].split('/')
        assert abs(float(env_avg) - average) <= 5e-5 and env_digest == row[3]
        old[key] = records

result = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
              old_source=SOURCE82, old_physical_games=9237, old_jobs=13,
              old_image_sha256=IMAGE82, old_records_revalidated=True,
              archive_scope='Only the 13 manifest jobs; unrelated stale archive members are not evidence for this run.',
              metadata_note='Archived binary_kind says Release; preserved actual snapshot bytes match the pinned official PGO image.',
              deck_comparison='Exact equal after CRLF-to-LF normalization; profile bytes equal. Neither input modified.',
              gt_accepted=False, generation_ready=False)
evidence = [Path(__file__), OLD / 'receipt.json', OLD / 'physical-reviewed.json',
            OLD / 'overnight.env', archive, image, snapshot, matrix, old_deck, new_deck,
            ROOT / 'decks/Coin Flip/Coin Flip.profile.json']
if '--compare' in sys.argv:
    # The strict current reader checks the live source/pins, normal terminal,
    # image, matrix, physical games and side stages before comparison proceeds.
    current_review = json.loads(subprocess.check_output(
        ['python3', str(READER), 'overnight', '--review'], text=True))
    assert current_review['physical_complete'] is True and current_review['source'] == SOURCE6B
    new_manifest = NEW / 'tier-logs/manifest.json'
    new_jobs = json.loads(new_manifest.read_text())['jobs']
    assert {j['name']: j for j in jobs} == {j['name']: j for j in new_jobs}
    current_cases = {c['key']: c for c in current_review['cases']}
    cases, changes = [], []
    for job in jobs:
        key = job['name']
        path = NEW / 'tier-logs/wins' / (key + '.wins')
        current = physical(path.read_text(), job['games'])
        delta = 0
        changed = worse = better = 0
        for gi, before in old[key].items():
            after = current[gi]
            difference = score(after[0]) - score(before[0])
            delta += difference
            worse += difference > 0
            better += difference < 0
            if before != after:
                changed += 1
                changes.append(dict(key=key, gi=gi, seed=job['seed'],
                                    old=before, new=after, delta=difference))
        cases.append(dict(key=key, games=job['games'], net_turns=delta,
                          changed=changed, slower=worse, faster=better,
                          old_average=sum(score(r[0]) for r in old[key].values()) / job['games'],
                          new_average=sum(score(r[0]) for r in current.values()) / job['games'],
                          old_footer_units_reported=int(rowmap[key][4]),
                          new_footer_units_reported=current_cases[key]['footer_units_reported']))
        evidence.append(path)
    play = [c for c in cases if re.fullmatch(r'coinflip_overnight_d5_s(?:4004|5005|6006|7007)', c['key'])]
    assert len(play) == 4 and sum(c['games'] for c in play) == 1200
    result.update(new_source=SOURCE6B, cases=cases, changed_games=changes,
                  net_turns=sum(c['net_turns'] for c in cases),
                  production_games=1200,
                  production_net_turns=sum(c['net_turns'] for c in play),
                  production_old_average=sum(c['old_average'] * c['games'] for c in play) / 1200,
                  production_new_average=sum(c['new_average'] * c['games'] for c in play) / 1200,
                  per_game_units_verified=False,
                  searched_slower=[c for c in changes if c['delta'] > 0 and '_d0_' not in c['key']],
                  current_physical_review=current_review,
                  interpretation='Source comparison only. Root must review every change and apply quality gates before GT promotion.')
    evidence.extend([READER, new_manifest, NEW / 'receipt.json'])
result['evidence_hashes'] = {str(p): sha(p) for p in evidence}
result['archive_member_hashes'] = members
print(json.dumps(result, indent=2))
