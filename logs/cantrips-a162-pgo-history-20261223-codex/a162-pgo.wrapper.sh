#!/bin/bash
set -u
out=/workspaces/MagicDeckTester/build/scratch/cantrips-analysis-20261222/convergence-reorder
printf '%s\n' "$$" > "$out/a162-pgo.wrapper.pid"
python3 "$out/build-a162-pgo.py" > "$out/a162-pgo.log" 2>&1
a162_wrapper_rc=$?
printf '%s\n' "$a162_wrapper_rc" > "$out/a162-pgo.wrapper.rc"
exit "$a162_wrapper_rc"
