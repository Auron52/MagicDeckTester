#!/usr/bin/env bash
# s12fix-vote3: -fsyntax-only on the touched translation units (run through scripts/box_lane.sh, 1 slot).
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/s12fix-vote3
B=/workspaces/MagicDeckTester/build/wt/ctl-int13kf
OUT=/workspaces/MagicDeckTester/build/scratch/s12fix-vote3
mkdir -p "$OUT"
INC=(-I"$W/src" -I"$B/generated" -I"$B/_deps/pugixml-src/src" -I"$B/_deps/nlohmann_json-src/include" -I"$B/_deps/doctest-src")
FLAGS=(-DMTG_HAVE_ZLIB -DNDEBUG -std=gnu++20 -fsyntax-only -Wno-stringop-overread)
rc=0
for f in test/unit/test_s12fix_vote3.cpp src/core/GameEngine.cpp src/ai/AIEngine.cpp; do
    echo "== $f"
    if /usr/bin/c++ "${FLAGS[@]}" "${INC[@]}" "$W/$f" > "$OUT/syntax.$(basename "$f").log" 2>&1; then
        echo "OK $f"
    else
        echo "FAIL $f"; rc=1
        head -60 "$OUT/syntax.$(basename "$f").log"
    fi
done
echo "rc=$rc"
touch "$OUT/syntax.DONE"
exit $rc
