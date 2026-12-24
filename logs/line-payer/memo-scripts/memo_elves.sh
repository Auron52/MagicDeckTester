#!/bin/bash
# elves x400 on the ab5 block (seed 8500001: the heavy HookA games, gi186 among them), 2 threads, arms alternated.
S=/workspaces/MagicDeckTester/build/scratch/line-payer-perf
cd /workspaces/MagicDeckTester/.claude/worktrees/line-payer-perf
export MTG_PGO=0 MTG_DUMP_WINS=1
for spec in "off1|MTG_LINE_PAYER_MEMO=0" "on1|" "lp0|MTG_LINE_PAYER=0" "off2|MTG_LINE_PAYER_MEMO=0" "on2|" "ver|MTG_LINE_PAYER_MEMO_VERIFY=1"; do
  a=${spec%%|*}; envs=${spec#*|}
  env $envs /usr/bin/time -v $S/mtg.m2 --batch $S/e400.json --threads 2 > $S/me.$a.out 2> $S/me.$a.err
done
touch $S/me.DONE
