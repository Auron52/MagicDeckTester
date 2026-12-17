#!/usr/bin/env bash
set -u
O=/workspaces/MagicDeckTester/build/scratch/duel/s1_utvara_capture_gate/ci
mkdir -p "$O"
gh run watch 49933523210 --exit-status > "$O/watch2.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/watch2.rc"
