#!/usr/bin/env bash
set -u
O=/workspaces/MagicDeckTester/build/scratch/duel/s1_attack_tokens_capture_gate/ci
mkdir -p "$O"
gh run watch 49937763226 --exit-status > "$O/watch.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/watch.rc"
