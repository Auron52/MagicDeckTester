#!/bin/bash
# RSS probe: duelleak (one thread, 20 duels d3) with the side-thread pool off vs on. DuelRunner.cpp (the pool) compiled
# alone and linked ahead of a COPY of the 20:41 libmtg-core.a (its DuelRunner member is then not pulled).
P=/workspaces/MagicDeckTester/build/scratch/duel/poolprobe
INC="-DMTG_HAVE_ZLIB -I/workspaces/MagicDeckTester/.claude/worktrees/duel/src -I/workspaces/MagicDeckTester/.claude/worktrees/duel/build/generated -I/workspaces/MagicDeckTester/.claude/worktrees/duel/build/_deps/pugixml-src/src -I/workspaces/MagicDeckTester/.claude/worktrees/duel/build/_deps/nlohmann_json-src/include"
cp /workspaces/MagicDeckTester/build/wt/duel/Release/libmtg-core.a $P/libmtg-core.a
/usr/bin/c++ -O2 -std=gnu++20 $INC -c /workspaces/MagicDeckTester/.claude/worktrees/duel/src/duel/DuelRunner.cpp -o $P/DuelRunner.o > $P/compile.log 2>&1 || { echo "rc=compile1" > $P/DONE; exit 1; }
/usr/bin/c++ -O2 -std=gnu++20 $INC -o $P/duelleak /workspaces/MagicDeckTester/build/scratch/duel/tlsprobe/duelleak.cpp $P/DuelRunner.o $P/libmtg-core.a /workspaces/MagicDeckTester/build/wt/duel/_deps/pugixml-build/Release/libpugixml.a /usr/lib/x86_64-linux-gnu/libz.so /usr/lib/x86_64-linux-gnu/libjemalloc.so -lpthread >> $P/compile.log 2>&1 || { echo "rc=compile2" > $P/DONE; exit 1; }
env -C /workspaces/MagicDeckTester/.claude/worktrees/duel MTG_DUEL_THREAD_POOL=0 $P/duelleak 20 3 > $P/off.txt 2>&1 &
p1=$!
env -C /workspaces/MagicDeckTester/.claude/worktrees/duel MTG_DUEL_THREAD_POOL=1 $P/duelleak 20 3 > $P/on.txt 2>&1 &
p2=$!
wait $p1; wait $p2
echo "rc=0" > $P/DONE
