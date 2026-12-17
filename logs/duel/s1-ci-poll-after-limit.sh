#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
RUN=$1
OUT=$2
mkdir -p "$OUT"
sleep 3600  # current GitHub API quota was exhausted at 00:09 UTC
while true; do
    if gh run view "$RUN" --json status,conclusion,headSha > "$OUT/status.tmp" 2> "$OUT/error.log"; then
        mv "$OUT/status.tmp" "$OUT/status.json"
        if python3 - "$OUT/status.json" <<'PY'
import json, sys
run = json.load(open(sys.argv[1]))
sys.exit(0 if run.get('status') == 'completed' else 1)
PY
        then
            python3 - "$OUT/status.json" > "$OUT/verdict.txt" <<'PY'
import json, sys
run = json.load(open(sys.argv[1]))
print('conclusion=' + str(run.get('conclusion')))
print('headSha=' + str(run.get('headSha')))
PY
            exit 0
        fi
        sleep 300
    elif rg -q 'rate limit exceeded' "$OUT/error.log"; then
        rm -f "$OUT/status.tmp"
        sleep 900
    else
        printf 'status query failed; see error.log\n' > "$OUT/STOPPED"
        exit 1
    fi
done
