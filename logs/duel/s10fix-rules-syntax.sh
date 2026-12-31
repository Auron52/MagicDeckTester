#!/bin/bash
# s10fix-rules: g++ -fsyntax-only on every changed translation unit (flags from int13i-heldup's compile_commands.json).
W=/workspaces/MagicDeckTester/.claude/worktrees/s10fix-rules
B=/workspaces/MagicDeckTester/.claude/worktrees/int13i-heldup/build
F="-DMTG_HAVE_ZLIB -I$W/src -I$W/test/unit -I$B/generated -I$B/_deps/pugixml-src/src -I$B/_deps/nlohmann_json-src/include -I$B/_deps/doctest-src -DNDEBUG -std=gnu++20 -fsyntax-only"
rc=0
for f in "$@"; do
  echo "== $f"
  nice -n 10 /usr/bin/c++ $F "$W/$f" || rc=1
done
echo "RC=$rc"
exit $rc
