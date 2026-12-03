#!/bin/bash
# Arm (a3) readout, after ee_replay_a3/ALL_DONE (and ee_replay_v4/ALL_DONE: arm (a)'s ee50 cells must be complete).
# 1. assemble (a3) (mapping-v4-a3, --ctrl-clock-swings 3) and (a) restricted to ee50 full-only (mapping-v4, default
#    swings) with the same schedule / baseline / scope; 2. report each; 3. the paired comparison (E per gauntlet deck,
#    mean, se, decks moving > 2 se, cell changes, cost). Outputs -> wip/ctrl-followon logs/control-mode/ee-v2-a3-*.
# No compute beyond python; safe to run any time after both chains are done. Re-running overwrites the outputs.
set -u
F=/workspaces/MagicDeckTester/.claude/worktrees/ctrl-followon
CM=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
A=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3
V4=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4
O=$F/logs/control-mode
for m in $A/ALL_DONE $V4/ALL_DONE; do [ -f $m ] || { echo "$m missing: the runs are not finished" >&2; exit 2; }; done
SB=$CM/logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json
C="--schedule $SB --baseline-dir $CM/logs/control-mode/baseline40-v4 --cap none --gauntlet-seeds 20 --games-subset $CM/logs/control-mode/subsets/ee50.json --no-without --ctrl-block rule --ctrl-attack hold"
set -e
env -C $F python3 scripts/control_replay.py assemble $C --mapping-dir $F/logs/control-mode/mapping-v4-a3 --ctrl-clock-swings 3 --out $O/ee-v2-a3-results.json
env -C $F python3 scripts/control_replay.py assemble $C --mapping-dir $CM/logs/control-mode/mapping-v4 --out $O/ee-v2-a-ee50-results.json
env -C $F python3 scripts/control_replay.py report $O/ee-v2-a3-results.json --out $O/ee-v2-a3-report.txt --json $O/ee-v2-a3-report.json > /dev/null
env -C $F python3 scripts/control_replay.py report $O/ee-v2-a-ee50-results.json --out $O/ee-v2-a-ee50-report.txt --json $O/ee-v2-a-ee50-report.json > /dev/null
python3 $O/ee-v2-a3-compare.py $O/ee-v2-a3-results.json $O/ee-v2-a-ee50-results.json \
  --a3-map $F/logs/control-mode/mapping-v4-a3 --a-map $CM/logs/control-mode/mapping-v4 \
  --a3-passes $A/pass* --v4-passes $V4/pass* --out $O/ee-v2-a3-vs-a.txt --json $O/ee-v2-a3-vs-a.json
echo "readout -> $O/ee-v2-a3-vs-a.txt (+ .json, ee-v2-a3-report.txt, ee-v2-a-ee50-report.txt)"
