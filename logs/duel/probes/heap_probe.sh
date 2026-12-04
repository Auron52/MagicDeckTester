#!/bin/bash
# jemalloc heap-profile probe for the duel RSS growth (Duel S1 successor, 2026-12-04). One pooled batch with
# jemalloc sampling on; heap dumps via gdb (sudo; ptrace_scope=1) at t=150 s and t=600 s; then stop the batch.
# usage: heap_probe.sh <bin> <manifest> <outdir>
BIN=$1; MAN=$2; O=$3
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
mkdir -p "$O"
env -C "$W" MALLOC_CONF="prof:true,lg_prof_sample:20,prof_prefix:$O/jeprof" "$BIN" --batch "$MAN" \
  --threads "$(nproc)" --cards-json "$W/src/cards/data/cards.json" > "$O/batch.out" 2> "$O/batch.err" &
P=$!
echo "$P" > "$O/mtg.pid"
t=0
while kill -0 "$P" 2>/dev/null; do
  r=$(awk '/VmRSS/{print $2}' /proc/$P/status 2>/dev/null)
  echo "$t $r" >> "$O/rss.tsv"
  if [ "$t" -eq 150 ] || [ "$t" -eq 600 ]; then
    sudo gdb -p "$P" -batch -ex 'call (int)mallctl("prof.dump", 0, 0, 0, 0)' > "$O/gdb_$t.log" 2>&1
    echo "dump t=$t rss_kb=$r duels=$(grep -c '^\[duel\] ' "$O/batch.err")" >> "$O/dumps.txt"
  fi
  if [ "$t" -ge 610 ]; then kill "$P"; fi
  sleep 10
  t=$((t + 10))
done
wait "$P"
echo "rc=$?" > "$O/DONE"
