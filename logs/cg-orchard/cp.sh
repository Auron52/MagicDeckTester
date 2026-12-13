#!/bin/bash
# cp.sh <arm> <seed> <choices>  -> prints the decision compactly
S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard
cd /workspaces/MagicDeckTester/.claude/worktrees/cg-orchard-claude
$S/arms/$1/mtg "decks/Creature Giving/Creature Giving.cod" --profile "decks/Creature Giving/Creature Giving.profile.json" --claude-play --seed $2 --max-turns 8 --reveal 6 --choices "$3" --cards-json $S/arms/$1/cards.json ${@:4} 2>/dev/null > /tmp/cg_cp_out.txt; echo "rc=$?"
python3 - <<'PY'
import json
t=open('/tmp/cg_cp_out.txt').read()
if '<<<CLAUDE_DECISION>>>' not in t: print(t[-1500:]); raise SystemExit
d=json.loads(t.split('<<<CLAUDE_DECISION>>>')[1].split('<<<END_DECISION>>>')[0])
nm=lambda L:[(c.get('name') or c.get('cardName') or c) if isinstance(c,dict) else c for c in (L or [])]
print('turn',d.get('turn'),'phase',d.get('phase'),'type',d.get('decision') or d.get('type'),'opp',d.get('opponent_life'))
me=d.get('me',{}); op=d.get('opponent',{}); print('hand',nm(me.get('hand') or d.get('hand'))); print('mybf',nm(me.get('battlefield'))); print('opp',op.get('life'),nm(op.get('battlefield'))); print('bf',nm(d.get('battlefield'))); print('oppbf',nm(d.get('opponent_battlefield')))
print('draws',nm(d.get('upcoming_draws')))
for k in ('plans','options','choices'):
    if k in d:
        for i,p in enumerate(d[k][:60]): print(i, json.dumps(p)[:220])
print('keys',list(d.keys()))
PY
