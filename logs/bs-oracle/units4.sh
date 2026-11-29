#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
./build.sh release -- --target mtg-test > $S/build-test4.log 2>&1 || { echo "build rc=$?" > $S/units4.DONE; exit 1; }
build/Release/mtg-test -tc='*retained continuation cache*,*fast Pareto*' > $S/unit4_new.log 2>&1; echo "new rc=$?" >> $S/unit4_new.log
echo skip-full >> $S/unit4_new.log
echo "units rc=$?" > $S/units4.DONE
