#!/usr/bin/env bash
set -u
O=/workspaces/MagicDeckTester/build/scratch/duel/s1_self_pumps_capture_gate/ci
mkdir -p "$O"
gh run watch 49938449549 --exit-status > "$O/watch.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/watch.rc"
