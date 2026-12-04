# For a seed and a mulligan prefix that reaches a bottom frame, hand every distinct bottom set to the shipped search.
import json, subprocess, sys, itertools
BIN, SEED, PREFIX, CORE = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
EXTRA = sys.argv[5:]
ROOT = '/workspaces/MagicDeckTester2/.claude/worktrees/keepmana'
DECK = 'decks/Keep Mana/Keep Mana.cod'; PROF = 'decks/Keep Mana/Keep Mana.profile.json'
def run(choices, auto=False):
    argv = ['taskset', '-c', CORE, BIN, DECK, '--profile', PROF, '--claude-play', '--seed', SEED, '--max-turns', '10',
            '--reveal', '6', '--choices', choices] + (['--choices-then-auto'] if auto else []) + EXTRA
    p = subprocess.run(argv, capture_output=True, text=True, cwd=ROOT)
    s = p.stdout; i = s.find('{')
    return json.JSONDecoder().raw_decode(s[i:])[0] if i >= 0 else None, p
d, _ = run(PREFIX)
hand = [h['name'] for h in d['hand']]; n = d['bottom_total']
seen = set()
for combo in itertools.combinations(range(len(hand)), n):
    key = tuple(sorted(hand[i] for i in combo))
    if key in seen: continue
    seen.add(key)
    picks = []; names = list(key); cur = PREFIX
    for step in range(n):
        f, _ = run(cur)
        fh = [h['name'] for h in f['hand']]
        idx = fh.index(names[step]); picks.append(idx); cur = cur + ',' + str(idx)
    r, p = run(cur, auto=True)
    print('bottom=%s choices=%s -> win_turn=%s won=%s' % (list(key), cur, r.get('win_turn') if r else None, r.get('won') if r else None))
    sys.stdout.flush()
