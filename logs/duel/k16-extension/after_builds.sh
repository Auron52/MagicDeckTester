#!/usr/bin/env bash
set -u
O=/workspaces/MagicDeckTester/build/scratch/duel/k16_extension
printf '%s\n' "$$" > "$O/waiter.pid"
while kill -0 2737574 2>/dev/null || kill -0 2739110 2>/dev/null; do
    sleep 30
done
printf '%s\n' 'local builds ended; starting pooled K comparison' > "$O/launch.log"
bash "$O/run.sh" >> "$O/launch.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/launch.DONE"
