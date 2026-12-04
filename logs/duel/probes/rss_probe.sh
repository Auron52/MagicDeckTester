#!/bin/bash
# RSS probe for the duel batch (Duel S1 successor agent, 2026-12-04). Runs ONE pooled batch, samples VmRSS every 10 s,
# and every 3 min attaches gdb (sudo; ptrace_scope=1) to print glibc malloc_stats() into the batch's stderr
# (per-arena system vs in-use bytes). At the end of the sample window it calls malloc_trim(0) once and records RSS
# before/after: a large drop = memory freed but retained by the allocator (fragmentation / arenas), not a leak.
# usage: rss_probe.sh <bin> <manifest> <outdir> [extra env assignments...]
BIN=$1; MAN=$2; O=$3; shift 3
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
mkdir -p "$O"
env -C "$W" "$@" "$BIN" --batch "$MAN" --threads "$(nproc)" --cards-json "$W/src/cards/data/cards.json" \
  --game-log-dir "$O" > "$O/batch.out" 2> "$O/batch.err" &
P=$!
echo "$P" > "$O/mtg.pid"
t=0
while kill -0 "$P" 2>/dev/null; do
  r=$(awk '/VmRSS/{print $2}' /proc/$P/status 2>/dev/null)
  th=$(awk '/Threads/{print $2}' /proc/$P/status 2>/dev/null)
  echo "$t $r $th" >> "$O/rss.tsv"
  if [ $((t % 300)) -eq 290 ]; then
    echo "=== malloc_stats t=$t" >> "$O/batch.err"
    sudo gdb -p "$P" -batch -ex 'call (void)malloc_stats()' > /dev/null 2>&1
  fi
  if [ "$t" -eq 900 ]; then
    b=$(awk '/VmRSS/{print $2}' /proc/$P/status)
    sudo gdb -p "$P" -batch -ex 'call (int)malloc_trim(0)' > /dev/null 2>&1
    a=$(awk '/VmRSS/{print $2}' /proc/$P/status)
    echo "trim t=$t before_kb=$b after_kb=$a" >> "$O/trim.txt"
  fi
  sleep 10
  t=$((t + 10))
done
wait "$P"
echo "rc=$?" > "$O/DONE"
