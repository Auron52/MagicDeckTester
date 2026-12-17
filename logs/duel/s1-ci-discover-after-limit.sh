#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
BRANCH=$1
PIN=$2
OUT=$3
mkdir -p "$OUT"
sleep 3600  # GitHub API quota was exhausted at 00:09 UTC
while true; do
    if gh run list --branch "$BRANCH" --limit 10 --json databaseId,headSha,status,conclusion \
        > "$OUT/list.tmp" 2> "$OUT/error.log"; then
        mv "$OUT/list.tmp" "$OUT/list.json"
        run=$(python3 - "$OUT/list.json" "$PIN" <<'PY'
import json, sys
for item in json.load(open(sys.argv[1])):
    if item.get('headSha') == sys.argv[2]:
        print(item['databaseId'])
        break
PY
)
        if [ -n "$run" ]; then
            printf '%s\n' "$run" > "$OUT/run_id"
            break
        fi
        sleep 300
    elif rg -q 'rate limit exceeded' "$OUT/error.log"; then
        rm -f "$OUT/list.tmp"
        sleep 900
    else
        printf 'run discovery failed; see error.log\n' > "$OUT/STOPPED"
        exit 1
    fi
done
while true; do
    if gh run view "$run" --json status,conclusion,headSha > "$OUT/status.tmp" 2> "$OUT/error.log"; then
        mv "$OUT/status.tmp" "$OUT/status.json"
        if python3 - "$OUT/status.json" <<'PY'
import json, sys
sys.exit(0 if json.load(open(sys.argv[1])).get('status') == 'completed' else 1)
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
        printf 'run status query failed; see error.log\n' > "$OUT/STOPPED"
        exit 1
    fi
done
