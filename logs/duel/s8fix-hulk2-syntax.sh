#!/bin/bash
# g++ -fsyntax-only on the files s8fix-hulk2 changes (flags from ctl-int11's compile_commands.json; no build).
set -u
P=/workspaces/MagicDeckTester/.claude/worktrees/s8fix-hulk2
B=/workspaces/MagicDeckTester/.claude/worktrees/ctl-int11/build
INC="-I$P/src -I$B/generated -I$B/_deps/pugixml-src/src -I$B/_deps/nlohmann_json-src/include -I$B/_deps/doctest-src"
FL="-DMTG_HAVE_ZLIB -O0 -DNDEBUG -std=gnu++20 -fsyntax-only"
rc=0
for f in "$@"; do
  case "$f" in
    test/*) extra="-Wno-stringop-overread -include /workspaces/MagicDeckTester/build/scratch/s8fix-hulk2/pch.hxx" ;;
    *) extra="" ;;
  esac
  if /usr/bin/c++ $FL $INC $extra "$P/$f"; then echo "OK $f"; else echo "FAIL $f"; rc=1; fi
done
exit $rc
