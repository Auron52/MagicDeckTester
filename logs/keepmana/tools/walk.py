# Follow the engine's own ai_choice through a claude-play game, printing each frame compactly.
# Usage: walk.py BIN SEED GI DEPTH STOP_TURN [--prefix CSV] [--show-plans N] [extra mtg args...]
import json, subprocess, sys, os
BIN, SEED, GI, DEPTH, STOP = sys.argv[1:6]
rest = sys.argv[6:]
prefix = []; showp = 0; extra = []
i = 0
while i < len(rest):
    if rest[i] == '--prefix': prefix = [int(x) for x in rest[i + 1].split(',') if x != '']; i += 2
    elif rest[i] == '--show-plans': showp = int(rest[i + 1]); i += 2
    else: extra.append(rest[i]); i += 1
ROOT = '/workspaces/MagicDeckTester2/.claude/worktrees/keepmana'
DECK = 'decks/Keep Mana/Keep Mana.cod'; PROF = 'decks/Keep Mana/Keep Mana.profile.json'
env = dict(os.environ); env.setdefault('MTG_BOTTOM_ROLLOUTS', '0')
def run(ch):
    argv = ['taskset', '-c', os.environ.get('WALK_CORE', '5'), BIN, DECK, '--profile', PROF, '--claude-play', '--seed', SEED,
            '--game-index', GI, '--depth', DEPTH, '--max-turns', '8', '--choices', ','.join(map(str, ch))] + extra
    p = subprocess.run(argv, capture_output=True, text=True, cwd=ROOT, env=env)
    s = p.stdout; k = s.find('<<<CLAUDE_DECISION>>>')
    if k < 0: return None, s[-600:]
    body = s[k + len('<<<CLAUDE_DECISION>>>'):s.find('<<<END_DECISION>>>')]
    return json.loads(body), None
ch = list(prefix)
while True:
    d, tail = run(ch)
    if d is None: print('END', tail.replace('\n', ' ')[-400:]); break
    t = d.get('type'); turn = d.get('turn', 0)
    me = d.get('me', {})
    ai = d.get('ai_choice')
    pick = ai.get('index') if isinstance(ai, dict) else ai
    if pick is None: pick = -1
    if t == 'main_phase':
        hand = [x.get('name') for x in me.get('hand', [])]
        bf = [x.get('name') + ('(T)' if x.get('tapped') else '') for x in me.get('battlefield', [])]
        plans = d.get('plans', [])
        chosen = next((pl.get('summary') or pl.get('label') for pl in plans if pl.get('index') == pick), None)
        print('k=%d T%s %s pool=%s nplans=%d pick=%s -> %s\n    hand=%s\n    bf=%s' % (len(ch), turn, d.get('phase'),
              me.get('floating_mana'), len(plans), pick, chosen, hand, bf))
        for pl in plans[:showp]: print('      ', pl.get('index'), (pl.get('summary') or pl.get('label'))[:160])
    else:
        print('k=%d T%s %s pick=%s' % (len(ch), turn, t, pick))
    if int(turn or 0) > int(STOP): break
    ch.append(pick)
print('CHOICES', ','.join(map(str, ch)))
