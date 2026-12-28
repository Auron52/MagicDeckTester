#!/usr/bin/env bash
# Syntax-check the files this branch changes (inference-only agent: no builds). Usage: s7fix-exec-syntax.sh <file>...
W=/workspaces/MagicDeckTester/.claude/worktrees/s7fix-exec
B=/workspaces/MagicDeckTester/.claude/worktrees/ctl-int11/build
rc=0
for f in "$@"; do
  echo "== $f"
  /usr/bin/c++ -DMTG_HAVE_ZLIB -DCMAKE_INTDIR=\"Release\" -I"$W/src" -I"$W/test/unit" -I"$W/test" -I"$B/generated" \
    -I"$B/_deps/pugixml-src/src" -I"$B/_deps/nlohmann_json-src/include" -I"$B/_deps/doctest-src/doctest" -I"$B/_deps/doctest-src" \
    -std=gnu++20 -fsyntax-only "$W/$f" || rc=1
done
echo "rc=$rc"
