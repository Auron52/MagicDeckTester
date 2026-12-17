"""Review the actual K18 recommend terminal; never launch games or adopt a profile."""
import datetime
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/donate-k18-20261216-codex'
O = P / 'build/scratch/claude-orchard/current-recovery-20261216/donate-k18-scout-20261217'
deck = W / 'decks/Donate/Donate.cod'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
read = lambda p: json.loads(p.read_text())
receipt_path = O / 'receipt.json'
r = read(receipt_path)
assert r['stage'] == 'CANONICAL_SCOUT_TERMINAL_REQUIRES_REVIEW'
assert r['returncode'] == 0 and not r.get('guard_fired')
assert r['workers'] == 32 and r['whole_cap_gib'] == 12
assert r['peak_bytes'] < 12 * 1024**3 and not r['adopted']
for pid, start in [(r['pid'], r['driver_starttime']),
                   (r['child_pid'], r['child_starttime'])]:
    stat = Path(f'/proc/{pid}/stat')
    assert not stat.exists() or stat.read_text().split(') ', 1)[1].split()[19] != str(start)
for proc in Path('/proc').iterdir():
    if not proc.name.isdigit():
        continue
    try:
        fields = (proc / 'stat').read_text().split(') ', 1)[1].split()
    except (FileNotFoundError, ProcessLookupError):
        continue
    assert fields[0] == 'Z' or int(fields[3]) != r['child_pid'], proc
for path, digest in r['pins'].items():
    assert sha(Path(path)) == digest, path
git = lambda *a: subprocess.check_output(['git', *a], cwd=W, text=True).strip()
assert r['source'] == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
assert {k: git('rev-parse', 'HEAD:' + k) for k in r['trees']} == r['trees']
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts', 'references')
profile = deck.with_suffix('.profile.json')
assert sha(profile) == 'a62bdffe0f7d62366bc0b5917d9c3e0c59138834f3aea3c33a23d8ff56f65312'
assert read(profile)['value_play'] == dict(expected_buckets=18, mull_gen_depth=1, mull_gen_budget_ms=1)
cache_path = deck.with_suffix('.keepmodel.gencache.json')
cache = read(cache_path)
assert cache['meta']['play_digest'] == '7923f378bab85c02'
assert cache['meta']['depth'] == 5 and cache['meta']['budget_ms'] == 20
assert len(cache['classes']) == 20  # Native classes; the two explicit merges follow discovery.
probe_path = deck.with_suffix('.keepmodel.exhaustive.raw.json.probe')
probe = read(probe_path)
buckets = probe['buckets']
assert len(buckets) == 18
assert {'Toxic Deluge', 'Innocent Blood'} in [set(b) for b in buckets]
assert {'Thoughtseize', 'Memory Lapse'} in [set(b) for b in buckets]
cards = ET.parse(deck).getroot().find("zone[@name='main']")
counts = {c.attrib['name']: int(c.attrib['number']) for c in cards}
flat = [n for b in buckets for n in b]
assert len(flat) == len(set(flat)) == 22 and set(flat) == set(counts)
caps = [sum(counts[n] for n in b) for b in buckets]
assert sum(caps) == 60
ways = [1] + [0] * 7
for cap in caps:
    ways = [sum(ways[h-j] for j in range(min(cap, h)+1)) for h in range(8)]
assert ways[1:] == [18, 166, 1048, 5103, 20457, 70329, 213146]
def fnv(text):
    h = 1469598103934665603
    for c in text.encode():
        h = ((h ^ c) * 1099511628211) & ((1 << 64)-1)
    return h
meta = probe['meta']
expected = dict(play_digest='7923f378bab85c02',
    deck_fp=fnv(''.join(n+',' for n in sorted(n for n,c in counts.items() for _ in range(c)))),
    bucket_fp=fnv(''.join('|'+''.join(n+',' for n in b) for b in buckets)),
    seed_base=1000000, R=40, max_mull=6, probes=400, threshold=0.01,
    K=18, equiv_seed=20260701, depth=1, budget_ms=1, max_turns=8,
    start_life=20, opp_heads=1, flip_eps=0.1, r_batch=8, se_prior=8,
    probe=True, floor_complete=True)
for key, value in expected.items():
    assert meta.get(key) == value, (key, meta.get(key), value)
assert len(meta['commit']) >= 7 and git('rev-parse', meta['commit'] + ':src') == r['source']
assert [sz['H'] for sz in probe['sizes']] == list(range(7, 0, -1))
physical = {}
for sz in probe['sizes']:
    h = sz['H']
    assert len(sz['entries']) == ways[h]
    seen = set()
    for entry in sz['entries']:
        comp = entry['comp']
        assert len(comp) == 18 and sum(comp) == h
        assert all(type(v) is int and 0 <= v <= cap for v,cap in zip(comp,caps))
        key = bytes(comp)
        assert key not in seen
        seen.add(key)
        assert entry['count'] == [1, 1] and all(type(c) is int for c in entry['count'])
        assert len(entry['sum']) == len(entry['sumsq']) == 2
        for total, square in zip(entry['sum'], entry['sumsq']):
            assert math.isfinite(total) and math.isfinite(square)
            assert 1 <= total <= 9 and total == int(total) and square == total * total
    physical[h] = len(seen) * 2
assert sum(physical.values()) == 620534
for suffix in ('.keepmodel.exhaustive.profile.json', '.keepmodel.exhaustive.profile.json.gz',
               '.keepmodel.exhaustive.raw.json', '.keepmodel.exhaustive.raw.json.journal'):
    assert not deck.with_suffix(suffix).exists(), suffix
log_path = O / 'phase.log'
log = log_path.read_text()
assert sha(log_path) == r['log_sha256']
assert 'recommend mode: stopping after the floor pass (no refine, no profile written).' in log
assert 'recommend: journal removed' in log
assert not any(s in log for s in ('WARNING: failed to write probe chunk', 'LEFT OUT', 'ABANDONED'))
fast = re.findall(r'projected FAST\s+\(adaptive,\s+R30\): ~([0-9.]+) h', log)
complete = re.findall(r'projected COMPLETE \(full bottom, R40\): ~([0-9.]+) h', log)
assert len(fast) == len(complete) == 1
review = dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
    review_passed=True, proceed_to='generate', profile_sha256=sha(profile),
    bindings={str(p): sha(p) for p in (receipt_path, log_path, cache_path, probe_path, profile)},
    exact_processes_absent=True, physical_cell_sides_by_hand_size=physical,
    total_cell_sides=sum(physical.values()), probe_meta=meta, peak_bytes=r['peak_bytes'],
    projected_fast_hours_rounded=float(fast[0]), projected_complete_hours_rounded=float(complete[0]),
    interpretation='Rough guide from the completed native scout, not a full-generation ETA guarantee.',
    adopted=False)
target = O / 'terminal-reviewed.json'
assert not target.exists(), 'Preserve every review'
temporary = target.with_suffix('.tmp')
temporary.write_text(json.dumps(review, indent=2) + '\n')
temporary.replace(target)
print(json.dumps(review, indent=2))
