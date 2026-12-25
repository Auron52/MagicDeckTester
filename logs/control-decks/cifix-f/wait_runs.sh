#!/bin/bash
# usage: wait_runs.sh <worktree> <branch>:<sha> ...   -- polls every 5 min until each branch's run for sha completes
wt="$1"; shift
while true; do
  all=1
  for spec in "$@"; do
    br="${spec%%:*}"; sha="${spec##*:}"
    st=$(env -C "$wt" gh run list --workflow build.yml --branch "$br" --limit 5 --json headSha,status,conclusion,databaseId \
         --jq ".[] | select(.headSha==\"$sha\") | \"\(.status) \(.conclusion) \(.databaseId)\"" | head -1)
    echo "$(date -u +%H:%M) $br $sha: ${st:-none}"
    case "$st" in completed*) ;; *) all=0 ;; esac
  done
  [ $all = 1 ] && break
  sleep 300
done
