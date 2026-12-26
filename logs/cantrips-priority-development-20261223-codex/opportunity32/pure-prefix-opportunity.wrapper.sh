#!/bin/bash
set -u
out=/workspaces/MagicDeckTester/build/scratch/cantrips-analysis-20261222/convergence-reorder
printf '%s\n' "$$" > "$out/pure-prefix-opportunity.wrapper.pid"
ulimit -s 65536
python3 "$out/pure-prefix-opportunity.py" run
opportunity_rc=$?
printf '%s\n' "$opportunity_rc" > "$out/pure-prefix-opportunity.wrapper.rc"
exit "$opportunity_rc"
