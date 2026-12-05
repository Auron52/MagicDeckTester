#!/bin/bash
# Units against the WORKTREE's data: a shadow root on the build volume whose every top-level entry is a symlink into
# the worktree (src/ decks/ test/ ...) except build/, which holds a COPY of the worktree's mtg-test. The test binary's
# data walk-up (HeuristicDefaults.h ResolveHeuristicDefaultsPath: up from /proc/self/exe) then finds the shadow root's
# src/ -> the worktree's, never the primary checkout's; the CWD is the shadow root, so CWD-relative paths agree.
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
R=/workspaces/MagicDeckTester/build/scratch/duel/s11/ut/root
O=/workspaces/MagicDeckTester/build/scratch/duel/s11/ut
mkdir -p "$R/build/Release"
for e in "$W"/* "$W"/.[a-z]*; do
  b=$(basename "$e"); [ "$b" = build ] && continue; [ "$b" = .git ] && continue
  [ -e "$R/$b" ] || ln -s "$e" "$R/$b"
done
cp "$W/build/Release/mtg-test" "$R/build/Release/mtg-test"
UNIT_PAR_DIR=$O/shards env -C "$R" bash "$W/scripts/unit_par.sh" "$R/build/Release/mtg-test" "$(nproc)" > "$O/units.log" 2>&1
echo "rc=$?" > "$O/DONE"
