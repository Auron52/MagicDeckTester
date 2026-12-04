#!/bin/bash
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/ctrl-keyword-audit
D=/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census
B=/workspaces/MagicDeckTester/build/scratch/ctrl-gang-rootcause/mtg.fix
CARDS=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3/cards.json
T=$D/run_base
cp "$D/cells/meta.json" "$T/meta.json"
echo "binary $B cards $CARDS" > "$T/launch.txt"
sha256sum "$B" >> "$T/launch.txt"
date -u +%FT%TZ > "$T/start"
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 3 -- env -C "$W" "$B" \
  --batch "$D/manifest_base.json" --cards-json "$CARDS" --threads 2 --game-log-dir "$T" > "$T/batch.out" 2> "$T/batch.err"
echo "rc=$?" > "$T/DONE"
date -u +%FT%TZ >> "$T/DONE"
