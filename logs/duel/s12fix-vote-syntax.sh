#!/bin/bash
# s12fix-vote: g++ -fsyntax-only on every changed translation unit (include dirs from ctl-int13k's build tree).
W=/workspaces/MagicDeckTester/.claude/worktrees/s12fix-vote
B=/workspaces/MagicDeckTester/build/wt/ctl-int13k
F="-DMTG_HAVE_ZLIB -I$W/src -I$B/generated -I$B/_deps/pugixml-src/src -I$B/_deps/nlohmann_json-src/include -I$B/_deps/doctest-src -DNDEBUG -std=gnu++20 -fsyntax-only"
rc=0
for f in "$@"; do
  echo "== $f"
  /usr/bin/c++ $F "$W/$f" || rc=1
done
echo "RC=$rc"
exit $rc
