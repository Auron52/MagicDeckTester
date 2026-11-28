#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=5 MTG_MANA_ORACLE_ONLY_MENU=32 MTG_MANA_ORACLE_HEAVY=1 \
  perf record -F 25 --call-graph dwarf,32768 -o $S/p5.perf $S/mtg.lf --batch $S/m5.json --threads 1 > $S/p5.out 2> >(grep -E "DECISION-COST|^=== MANA ORACLE:" > $S/p5.err)
perf report -i $S/p5.perf --no-children --stdio --no-call-graph 2>/dev/null | grep -v "^#" | grep "%" | head -60 > $S/p5.self.txt
perf report -i $S/p5.perf --children --stdio --no-call-graph 2>/dev/null | grep -v "^#" | grep -E "^ +[0-9]" | head -120 > $S/p5.children.txt
echo done > $S/perf5.DONE
