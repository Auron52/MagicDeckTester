import json, subprocess, sys
BIN, SEED, CH = sys.argv[1], sys.argv[2], sys.argv[3]
ROOT = '/workspaces/MagicDeckTester2/.claude/worktrees/keepmana'
argv = ['taskset', '-c', '3', BIN, 'decks/Keep Mana/Keep Mana.cod', '--profile', 'decks/Keep Mana/Keep Mana.profile.json',
        '--claude-play', '--seed', SEED, '--max-turns', '10', '--reveal', '6', '--choices', CH] + sys.argv[4:]
p = subprocess.run(argv, capture_output=True, text=True, cwd=ROOT)
s = p.stdout; d = json.JSONDecoder().raw_decode(s[s.find('{'):])[0]
me = d.get('me', {})
print('type', d.get('type'), 'turn', d.get('turn'), d.get('phase'), 'ai_choice', d.get('ai_choice'), 'pool', me.get('floating_mana'))
print('hand', [x.get('name') for x in me.get('hand', [])])
print('bf', [x.get('name') + ('(T)' if x.get('tapped') else '') for x in me.get('battlefield', [])])
print('upcoming', d.get('upcoming_draws'))
for pl in d.get('plans', [])[:80]:
    print('  ', pl.get('index'), pl.get('summary') or pl.get('label'))
for o in d.get('options', [])[:30]:
    print('  opt', o)
