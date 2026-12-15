"""Read-only terminal Donate scout audit. Never launches or adopts an artifact."""
import argparse
import datetime
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--review', action='store_true')
args = parser.parse_args()
if not args.review:
    print('PREPARED: requires normal terminal scout; writes no approval or artifact')
    raise SystemExit(0)
P = Path('/workspaces/MagicDeckTester')
R = P/'.claude/worktrees/donate-mulligan-20261215-codex'
O = P/'logs/Donate_mullgen/fallback-20261215/scout'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
read = lambda p: json.loads(p.read_text())
receipt = read(O/'receipt.json')
assert receipt['stage']=='COMPLETE_SCOUT' and receipt['returncode']==0
assert not receipt.get('guard_fired')
for key in ('pid', 'child_pid'):
    assert not Path('/proc/'+str(receipt[key])).exists(), key
for proc in Path('/proc').iterdir():
    if not proc.name.isdigit():
        continue
    try:
        fields = (proc/'stat').read_text().split(') ', 1)[1].split()
    except (FileNotFoundError, ProcessLookupError):
        continue
    assert fields[0]=='Z' or int(fields[3])!=receipt['child_pid'], proc
for path, digest in receipt['pins'].items():
    assert sha(Path(path))==digest, path
git = lambda *a: subprocess.check_output(['git',*a], cwd=R, text=True).strip()
assert git('rev-parse','HEAD')=='3186a4a9dba0d05d330bfa74818c9b6e9f7bef25'
assert {k:git('rev-parse','HEAD:'+k) for k in receipt['trees']}==receipt['trees']
assert not git('status','--porcelain','--','src','test','scripts','references')
deck = R/'decks/Donate/Donate.cod'
profile = deck.with_suffix('.profile.json')
assert sha(profile)==receipt['profile_after_sha256']
assert receipt['deck_sibling_hashes']=={p.name:sha(p) for p in deck.parent.iterdir() if p.is_file()}
for suffix in ('.value.json', '.keepmodel.exhaustive.profile.json',
               '.keepmodel.exhaustive.profile.json.gz', '.keepmodel.exhaustive.raw.json',
               '.keepmodel.exhaustive.raw.json.journal'):
    assert not deck.with_suffix(suffix).exists(), suffix
cache_path = deck.with_suffix('.keepmodel.gencache.json')
cache = read(cache_path)
settings = P/'logs/Donate_mullgen/fallback-reviews-20261215/settings'
old_path = settings/'discovery-cache.json'
assert sha(old_path)==read(settings/'terminal-reviewed.json')['cache_sha256']
old_cache = read(old_path)
assert cache['classes']==old_cache['classes'], 'Discovery moved: review before generation'
old_meta = old_cache['meta'].copy()
old_meta['play_digest'] = '7923f378bab85c02'
assert cache['meta']==old_meta
buckets = [c['members'] for c in cache['classes']]
assert len(buckets)==20
cards = ET.parse(deck).getroot().find("zone[@name='main']")
counts = {c.attrib['name']:int(c.attrib['number']) for c in cards}
flat = [n for b in buckets for n in b]
assert len(flat)==len(set(flat))==22 and set(flat)==set(counts)
caps = [sum(counts[n] for n in b) for b in buckets]
assert sum(caps)==60
ways = [1]+[0]*7
for cap in caps:
    ways = [sum(ways[h-j] for j in range(min(cap,h)+1)) for h in range(8)]
def fnv(s):
    h = 1469598103934665603
    for c in s.encode():
        h = ((h ^ c)*1099511628211) & ((1<<64)-1)
    return h
deck_fp = fnv(''.join(n+',' for n in sorted(n for n,c in counts.items() for _ in range(c))))
bucket_fp = fnv(''.join('|'+''.join(n+',' for n in b) for b in buckets))
probe_path = deck.with_suffix('.keepmodel.exhaustive.raw.json.probe')
probe = read(probe_path)
assert probe['buckets']==buckets
meta = probe['meta']
expected = dict(play_digest='7923f378bab85c02', bucket_fp=bucket_fp, deck_fp=deck_fp,
                seed_base=1000000, R=40, max_mull=6, probes=400, threshold=0.01,
                K=20, equiv_seed=20260701, depth=1, budget_ms=1, max_turns=8,
                start_life=20, opp_heads=1, flip_eps=0.1, r_batch=8, se_prior=8,
                probe=True, floor_complete=True)
for key, value in expected.items():
    assert meta.get(key)==value, (key,meta.get(key),value)
assert git('rev-parse','HEAD').startswith(meta['commit']) and len(meta['commit'])>=7
assert [sz['H'] for sz in probe['sizes']]==list(range(7,0,-1))
physical = {}
for sz in probe['sizes']:
    h = sz['H']
    assert len(sz['entries'])==ways[h], (h,len(sz['entries']),ways[h])
    seen = set()
    for e in sz['entries']:
        comp = e['comp']
        assert len(comp)==20 and sum(comp)==h
        assert all(type(v) is int and 0<=v<=cap for v,cap in zip(comp,caps))
        key = bytes(comp)
        assert key not in seen, (h,comp)
        seen.add(key)
        assert e['count']==[1,1] and all(type(c) is int for c in e['count']), (h,comp,e['count'])
        assert len(e['sum'])==len(e['sumsq'])==2
        for total, square in zip(e['sum'], e['sumsq']):
            assert type(total) in (int,float) and type(square) in (int,float)
            assert math.isfinite(total) and math.isfinite(square)
            assert 1<=total<=9 and total==int(total) and square==total*total
    physical[h] = len(seen)*2
log_path = O/'phase.log'
log = log_path.read_text()
assert 'recommend mode: stopping after the floor pass (no refine, no profile written).' in log
assert 'recommend: journal removed' in log
assert 'WARNING: failed to write probe chunk' not in log
assert 'LEFT OUT' not in log and 'ABANDONED' not in log
fast = re.findall(r'projected FAST\s+\(adaptive,\s+R30\): ~([0-9.]+) h',log)
complete = re.findall(r'projected COMPLETE \(full bottom, R40\): ~([0-9.]+) h',log)
assert len(fast)==len(complete)==1
assert sum(physical.values())==1125216
print(json.dumps(dict(audited=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                     physical_review_passed=True, receipt_sha256=sha(O/'receipt.json'),
                     phase_log_sha256=sha(log_path), probe_sha256=sha(probe_path),
                     cache_sha256=sha(cache_path), profile_sha256=sha(profile),
                     probe_meta=meta, cell_sides_by_hand_size=physical,
                     total_cell_sides=sum(physical.values()),
                     projected_fast_hours_rounded=float(fast[0]),
                     projected_complete_hours_rounded=float(complete[0]),
                     interpretation='Projection is a rough guide; root feasibility review still required. No approval written.'),indent=2))
