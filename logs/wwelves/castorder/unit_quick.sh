#!/bin/bash
# unit_quick.sh [doctest args]: compile test/unit/test_elves.cpp ALONE against this worktree's built libmtg-core.a and
# run it (an iteration aid while the full mtg-test target builds; the same flags as mtg-test minus the PCH).
set -e
W=/workspaces/MagicDeckTester/.claude/worktrees/elves-castorder
B=/workspaces/MagicDeckTester/build/wt/elves-castorder
O=/workspaces/MagicDeckTester/build/scratch/castorder/ut
mkdir -p $O
[ -f $O/main.o ] || { printf '#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN\n#include <doctest/doctest.h>\n' > $O/main.cpp;
  c++ -I$B/_deps/doctest-src -O1 -std=gnu++20 -c $O/main.cpp -o $O/main.o; }
INC="-DMTG_HAVE_ZLIB -I$W/src -I$W/build/generated -I$B/_deps/pugixml-src/src -I$B/_deps/nlohmann_json-src/include -I$B/_deps/doctest-src -I$W/test/unit"
c++ $INC -DNDEBUG -std=gnu++20 -O1 -Wno-stringop-overread -c $W/test/unit/test_elves.cpp -o $O/test_elves.o
c++ -O1 $O/main.o $O/test_elves.o $B/Release/libmtg-core.a $B/_deps/pugixml-build/Release/libpugixml.a /usr/lib/x86_64-linux-gnu/libz.so /usr/lib/x86_64-linux-gnu/libjemalloc.so -lpthread -o $O/elves_ut
cd $W && $O/elves_ut "$@"
