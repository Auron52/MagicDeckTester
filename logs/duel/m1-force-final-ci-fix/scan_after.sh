#!/usr/bin/env bash
# Strict post-batch audit of selected Force responses and later windows.
set -u
R=/workspaces/MagicDeckTester
P=$R/build/scratch/duel/m1_force_final_ci_fix_ab
O=$P/trace_audit
S=$R/logs/duel/m1-force-final-ci-fix/scan_ab60.py
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'Force trace audit already terminal'
[ "$(sha256sum "$S" | cut -d' ' -f1)" = 5c174f9ed49dc0d9acb717973947e4678b2a55a4117773309e18c5e399056087 ] \
    || fail 'Force trace scanner changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Force paired batch stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Force paired batch failed'
[ "$(sha256sum "$S" | cut -d' ' -f1)" = 5c174f9ed49dc0d9acb717973947e4678b2a55a4117773309e18c5e399056087 ] \
    || fail 'Force trace scanner changed after batch'
python3 "$S" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/scan.DONE"
[ "$rc" -eq 0 ] || fail 'Force trace scan failed'
printf 'rc=0\n' > "$O/ALL.DONE"
