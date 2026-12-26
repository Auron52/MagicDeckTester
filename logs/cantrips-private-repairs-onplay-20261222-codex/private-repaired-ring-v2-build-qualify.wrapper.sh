#!/bin/bash
set -u
out=/workspaces/MagicDeckTester/build/scratch/cantrips-analysis-20261222/convergence-reorder
printf '%s\n' "$$" > "$out/private-repaired-ring-v2-build-qualify.wrapper.pid"
ulimit -s 65536
cd /workspaces/MagicDeckTester/.claude/worktrees/cantrips-convergence-20261222-codex || exit 90
python3 - <<'BUILD'
import os,subprocess
base={k:v for k,v in os.environ.items()if not k.startswith(('MTG_','DOCTEST_'))}
base.update(MTG_BUILD_STAGED='1',MTG_BUILD_JOBS='2')
raise SystemExit(subprocess.run(['./build.sh','release','--','--target','mtg','mtg-analyze','mtg-cantrips-test','mtg-regression-test','mtg-test'],env=base).returncode)
BUILD
repair_build_rc=$?
printf '%s\n' "$repair_build_rc" > "$out/private-repaired-ring-v2-build.wrapper.rc"
if [ "$repair_build_rc" -eq 0 ]; then
python3 "$out/qualify-private-repaired-ring-v2.py" private
repair_build_rc=$?
fi
printf '%s\n' "$repair_build_rc" > "$out/private-repaired-ring-v2-build-qualify.wrapper.rc"
exit "$repair_build_rc"
