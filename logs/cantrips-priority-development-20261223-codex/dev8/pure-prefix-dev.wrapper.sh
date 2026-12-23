#!/bin/bash
set -u
out=/workspaces/MagicDeckTester/build/scratch/cantrips-analysis-20261222/convergence-reorder
printf '%s\n' "$$" > "$out/pure-prefix-dev.wrapper.pid"
ulimit -s 65536
# Stage was explicitly created after all eleven v5 qualification checks passed.
# The immutable snapshot exists; never stage twice or overwrite its evidence.
python3 "$out/run-pure-prefix-dev.py"
priority_dev_rc=$?
if [ "$priority_dev_rc" -eq 0 ]; then
python3 "$out/compare-pure-prefix-dev.py" > "$out/pure-prefix-dev.compare.log" 2>&1
priority_dev_rc=$?
fi
printf '%s\n' "$priority_dev_rc" > "$out/pure-prefix-dev.wrapper.rc"
exit "$priority_dev_rc"
