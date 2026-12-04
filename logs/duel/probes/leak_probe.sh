#!/bin/bash
# Exit-time jemalloc heap profile (live at exit = leaked or process-global). usage: leak_probe.sh <bin> <manifest> <outdir>
BIN=$1; MAN=$2; O=$3
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
mkdir -p "$O"
env -C "$W" MALLOC_CONF="prof:true,prof_final:true,prof_leak:true,lg_prof_sample:17,prof_prefix:$O/jeprof" "$BIN" --batch "$MAN" \
  --threads "$(nproc)" --cards-json "$W/src/cards/data/cards.json" > "$O/batch.out" 2> "$O/batch.err"
echo "rc=$?" > "$O/DONE"
