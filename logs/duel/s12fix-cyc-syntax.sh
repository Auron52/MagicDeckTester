#!/bin/bash
# s12fix-cyc: -fsyntax-only of the changed files (ctl-int13k's Release compile_commands, paths rewritten to this tree).
W=/workspaces/MagicDeckTester/.claude/worktrees/s12fix-cyc
S=/workspaces/MagicDeckTester/build/scratch/s12fix-cyc
mkdir -p $S/syntax
python3 $W/logs/duel/s12fix-cyc-syntax.py /workspaces/MagicDeckTester/build/wt/ctl-int13k/compile_commands.json $S/syntax 1 \
  $W/test/unit/test_s12fix_cyc.cpp $W/src/ai/duel/CycloneDuel.cpp $W/src/ai/DuelDefenderModel.cpp $W/src/ai/AIEngine.cpp $W/src/ai/TurnSolver.cpp \
  > $S/syntax.log 2>&1
echo "rc=$? $(date -u +%FT%TZ)" > $S/syntax.DONE
