#!/usr/bin/env bash
# Claude 2026-12-17: wake when any duel gate marker (ALL.DONE / STOPPED / *.DONE / *.OK) appears or
# changes under build/scratch/duel, or after MAX seconds (default 6600 = 110 min) so the waiter can be re-armed.
set -u
R=/workspaces/MagicDeckTester
MAX=${1:-6600}
snap() {
    find "$R/build/scratch/duel" -maxdepth 3 \( -name 'ALL.DONE' -o -name 'STOPPED' -o -name '*.DONE' \
        -o -name '*.OK' -o -name 'DONE' \) -newermt '2026-12-16' -printf '%p %T@\n' 2>/dev/null | sort
}
base=$(snap)
start=$(date +%s)
while :; do
    sleep 60
    now=$(snap)
    if [ "$now" != "$base" ]; then
        echo "CHANGED at $(date -u +%H:%M:%S)"
        diff <(printf '%s\n' "$base") <(printf '%s\n' "$now") | grep '^[<>]'
        exit 0
    fi
    if [ $(( $(date +%s) - start )) -ge "$MAX" ]; then echo "TIMEOUT-REARM $(date -u +%H:%M:%S)"; exit 75; fi
done
