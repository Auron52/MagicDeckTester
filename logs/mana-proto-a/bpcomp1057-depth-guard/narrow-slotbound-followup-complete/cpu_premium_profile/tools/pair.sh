#!/bin/bash
# both arms concurrently, 1 thread each, dwarf callgraph
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile; B=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim/build/Profile/mtg
for st in "$@"; do
  THREADS=1 bash $S/tools/runarm.sh $B $st sidecar $S/cg-$st-sidecar -e cpu-clock -F 149 --call-graph dwarf,16384 &
  THREADS=1 bash $S/tools/runarm.sh $B $st original $S/cg-$st-original -e cpu-clock -F 149 --call-graph dwarf,16384 &
  wait
done
touch $S/PAIRS_DONE
