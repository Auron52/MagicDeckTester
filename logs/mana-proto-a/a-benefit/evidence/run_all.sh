#!/bin/bash
# Replays every A gain in blocks 1552000/1553000, both arms, one at a time, single-threaded, niced.
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a-benefit
O=$S/replays
B=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
python3 -c "
import json
order={'Elves':0,'Bruna':2,'MerfolkTurns':3,'Fungus':4,'MazesEnd':5,'TreasureHunt':6,'EldraziDisplacerFlicker':7,'BloodSun':8}
import os; only=os.environ.get('ONLY','').split()
for x in sorted(json.load(open('$S/gains.json')),key=lambda x:(order.get(x[0],9),x[1])):
  if not only or x[0] in only: print(x[1], x[4], sep='\t')" | while IFS=$'\t' read g deck; do
  [ -f "$O/trial_$g.out" ] && continue
  ( export MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT_EXT=0
    mkdir -p $O/old_$g; nice -n 10 $B "$deck" --games 1 --seed $g --game-index $g --max-turns 8 --threads 1 --log-dir $O/old_$g > $O/old_$g.out 2>&1 )
  ( export MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT=1 MTG_MANA_SOLVER_AUGMENT_EXT=0 MTG_MANA_PLAN_CERT=1 MTG_MANA_IDEAL_ORDER=1 MTG_MANA_NATIVE_TAIL=1 MTG_AUGMENT_NONBINDING_BOUND=1 MTG_AUGMENT_NO_PLAN_PRICE=1 MTG_AUGMENT_LAZY_CAND_RESET=1
    mkdir -p $O/trial_$g; nice -n 10 $B "$deck" --games 1 --seed $g --game-index $g --max-turns 8 --threads 1 --log-dir $O/trial_$g > $O/trial_$g.out 2>&1 )
done
[ -z "$ONLY" ] && echo done > $O/DONE
