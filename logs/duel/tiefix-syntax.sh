#!/bin/bash
# tiefix: -fsyntax-only on the touched TUs, flags from build/wt/ctl-int11/compile_commands.json with this tree's src.
W=/workspaces/MagicDeckTester/.claude/worktrees/tiefix
B=/workspaces/MagicDeckTester/build/wt/ctl-int11
FL="-DMTG_HAVE_ZLIB -I$W/src -I$B/generated -I$B/_deps/pugixml-src/src -I$B/_deps/nlohmann_json-src/include -I$B/_deps/doctest-src -O0 -DNDEBUG -std=gnu++20 -Wno-stringop-overread -fsyntax-only"
rc=0
for f in "$@"; do
  echo "== $f"
  /usr/bin/c++ $FL "$W/$f" || rc=1
done
exit $rc
