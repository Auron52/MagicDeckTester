#!/usr/bin/env bash
ulimit -s 65536
cd /workspaces/MagicDeckTester/build/runs/cantrips-baseline-followup-20261222-codex
env MTG_BIN=/workspaces/MagicDeckTester/build/runs/cantrips-baseline-followup-20261222-codex/bin/mtg MTG_ANALYZE_BIN=/workspaces/MagicDeckTester/build/runs/cantrips-baseline-followup-20261222-codex/bin/mtg-analyze MTG_HEURISTIC_DEFAULTS_FILE=/workspaces/MagicDeckTester/build/runs/cantrips-baseline-followup-20261222-codex/src/ai/data/heuristic_defaults.env MTG_RSS_CAP_GB=6 MTG_TRACE=discard MTG_SHED_STATS=1 MTG_ESC_SKIP_LOG=1 MTG_DUMP_WINS=1 MTG_DUMP_UNITS=1 MTG_CANTRIPS_BUCKETS=0 MTG_CANTRIPS_CANTRIP_PRUNE=0 MTG_CANTRIPS_SCRY_PRUNE=0 MTG_CANTRIPS_REORDER_PRUNE=0 python3 run-driver.py cost >cost.stdout 2>cost.stderr
measurement_rc=$?
printf '%s\n' "$measurement_rc" >cost.rc
exit "$measurement_rc"
