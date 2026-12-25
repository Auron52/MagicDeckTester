#!/bin/bash
# usage: wait_any.sh <run_id> ...   -- polls every 5 min; exits as soon as ANY listed run is completed,
# printing the completed ones (id status conclusion). Run from a git dir via env -C.
W=/workspaces/MagicDeckTester
while true; do
  done_any=0
  for id in "$@"; do
    st=$(env -C "$W" gh run view "$id" --json status,conclusion,headBranch --jq '"\(.status) \(.conclusion) \(.headBranch)"' 2>&1)
    echo "$(date -u +%H:%M) $id: $st"
    case "$st" in completed*) done_any=1 ;; esac
  done
  [ $done_any = 1 ] && break
  sleep 300
done
