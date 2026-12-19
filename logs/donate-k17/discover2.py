"""K17 native discovery via canonical mullgen_finalize.discover_k (not main())."""
import datetime, hashlib, json, subprocess, sys
from pathlib import Path
W = Path('/workspaces/MagicDeckTester/.claude/worktrees/donate-k17-20261219-claude')
O = Path('/workspaces/MagicDeckTester/build/scratch/claude-donate-k17/discovery2')
sys.path.insert(0, str(W / 'scripts'))
from mullgen_finalize import discover_k
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
sha = lambda p: hashlib.sha256(Path(p).read_bytes()).hexdigest()
deck = W / 'decks/Donate/Donate.cod'; profile = deck.with_suffix('.profile.json')
policy = deck.with_suffix('.buckets.json'); cards = W / 'src/cards/data/cards.json'
binary = W / 'build/PGO/mtg-analyze'
assert subprocess.check_output(['git','rev-parse','HEAD:src'], cwd=W, text=True).strip() == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
assert not subprocess.check_output(['git','status','--porcelain','--','src','scripts','decks/Donate'], cwd=W, text=True).strip()
assert sha(binary) == '01eacbfdba5013dede42bb3e1856a98cd807905e823b0aa2b279b543aa78b98e'
vp = json.loads(profile.read_text())['value_play']
assert vp == dict(expected_buckets=18, mull_gen_depth=1, mull_gen_budget_ms=1), vp
r = dict(started=now(), policy_sha=sha(policy), profile_sha=sha(profile), binary_sha=sha(binary), value_play=vp)
orig = subprocess.run
def rec(*a, **k):
    res = orig(*a, **k); r['native_rc'] = res.returncode; return res
subprocess.run = rec
k, blob = discover_k(deck, str(cards), str(binary), play=vp)
r.update(k=k, finished=now())
(O / 'discovery-output.txt').write_text(blob)
(O / 'result.json').write_text(json.dumps(r, indent=2) + '\n')
print(json.dumps(r), flush=True)
sys.exit(0 if (k is not None and r.get('native_rc') == 0) else 1)
