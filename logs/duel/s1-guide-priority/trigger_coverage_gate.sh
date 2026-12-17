#!/usr/bin/env bash
# Verify that both parity fixtures actually reach the intended trigger paths.
set -u
R=/workspaces/MagicDeckTester
O=$R/build/scratch/duel/s1_guide_priority_validation/routes
C=$O/coverage
SCRIPT=$R/logs/duel/s1-priority-route/verify_trigger_coverage.py
SCRIPT_SHA=243a67b0236e777c5abb6e9db540c9c0adfc655f22b2f145105d570f5aad8aae
mkdir -p "$C"
fail() { printf '%s\n' "$1" > "$C/STOPPED"; exit 1; }
[ ! -e "$C/ALL.DONE" ] && [ ! -e "$C/STOPPED" ] || fail 'coverage gate already terminal'
[ "$(sha256sum "$SCRIPT" | cut -d' ' -f1)" = "$SCRIPT_SHA" ] || fail 'coverage verifier changed'
until [ -e "$O/ALL.DONE" ]; do
    [ ! -e "$O/STOPPED" ] || fail 'route parity gate stopped'
    sleep 30
done
[ "$(cat "$O/ALL.DONE")" = rc=0 ] || fail 'route parity gate failed'
[ "$(sha256sum "$SCRIPT" | cut -d' ' -f1)" = "$SCRIPT_SHA" ] || fail 'coverage verifier changed'
python3 "$SCRIPT" "$O" > "$C/result.txt" 2>&1 || fail 'attack trigger coverage failed'
printf 'rc=0\n' > "$C/ALL.DONE"
