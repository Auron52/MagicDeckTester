#!/bin/bash
# spd-prunecyc: g++ -fsyntax-only over every touched translation unit (flags from ctl-int13kf's compile_commands.json).
W=/workspaces/MagicDeckTester/.claude/worktrees/spd-prunecyc
B=/workspaces/MagicDeckTester/.claude/worktrees/ctl-int13kf/build
OUT=/workspaces/MagicDeckTester/build/scratch/spd-prunecyc
mkdir -p "$OUT"
FL="-DMTG_HAVE_ZLIB -I$W/src -I$B/generated -I$B/_deps/pugixml-src/src -I$B/_deps/nlohmann_json-src/include -I$B/_deps/doctest-src -std=gnu++20 -Wno-stringop-overread -fsyntax-only"
RC=0
for f in src/ai/duel/CycloneDuel.cpp src/ai/duel/EnchantedEveningDuel.cpp test/unit/test_spd_prunecyc.cpp src/ai/DecisionProviders.cpp src/ai/TurnSolver.cpp; do
  echo "== $f $(date -u +%H:%M:%S)"
  /usr/bin/c++ $FL "$W/$f" 2>&1 | head -60
  r=${PIPESTATUS[0]}
  echo "rc=$r"
  [ "$r" -ne 0 ] && RC=1
done
echo "ALL_RC=$RC"
date -u > "$OUT/DONE"
