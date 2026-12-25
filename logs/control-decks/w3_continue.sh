#!/usr/bin/env bash
# usage: premerge_continue.sh <orig-hash> "<note>"   -- refuses if any conflicted/staged file still has markers.
W=/workspaces/MagicDeckTester/.claude/worktrees/w3-premerge
LOG=/workspaces/MagicDeckTester/logs/control-decks/w3-premerge-picks.log
files=$(git -C "$W" diff --name-only --diff-filter=U; git -C "$W" diff --cached --name-only)
for f in $(echo "$files" | sort -u); do
  [ -f "$W/$f" ] || continue
  if grep -qE '^(<<<<<<< |>>>>>>> |\|\|\|\|\|\|\| )' "$W/$f"; then echo "MARKERS LEFT in $f"; exit 1; fi
done
python3 /workspaces/MagicDeckTester/logs/control-decks/premerge_jsoncheck.py "$W" || exit 3
git -C "$W" add -A src scripts tools test CMakeLists.txt docs 2>/dev/null
git -C "$W" -c core.editor=true cherry-pick --continue >/dev/null || exit 2
echo "$(git -C "$W" rev-parse --short HEAD) <- $1 [$2]" | tee -a "$LOG"
