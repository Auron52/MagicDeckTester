#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
./build.sh release -- --target mtg-test > $S/build-test3.log 2>&1 || { echo "build rc=$?" > $S/units3.DONE; exit 1; }
build/Release/mtg-test -tc='*retained continuation cache*,*fast Pareto*' > $S/unit3_new.log 2>&1; echo "new rc=$?" >> $S/unit3_new.log
UNIT_PAR_DIR=$S/unit_par3 bash scripts/unit_par.sh build/Release/mtg-test 2 > $S/unit_par3.log 2>&1
echo "units rc=$?" > $S/units3.DONE
