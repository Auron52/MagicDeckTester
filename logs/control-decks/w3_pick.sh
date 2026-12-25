#!/usr/bin/env bash
# usage: premerge_pick.sh <hash>...   picks in order; stops at the first conflict.
W=/workspaces/MagicDeckTester/.claude/worktrees/w3-premerge
CHK=/workspaces/MagicDeckTester/logs/control-decks/premerge_jsoncheck.py
LOG=/workspaces/MagicDeckTester/logs/control-decks/w3-premerge-picks.log
for h in "$@"; do
  subj=$(git -C "$W" log -1 --format=%s "$h")
  out=$(git -C "$W" -c merge.conflictstyle=diff3 cherry-pick --allow-empty "$h" 2>&1)
  rc=$?
  if [ $rc -ne 0 ]; then
    if git -C "$W" diff --name-only --diff-filter=U | grep -q .; then
      files=$(git -C "$W" diff --name-only --diff-filter=U)
      if ! echo "$files" | grep -qvE '^(CMakeLists.txt|scripts/audit_viewer_decisions.py|src/cards/data/scryfall_reference.json|src/duel/FcDiagMembers.inc|scripts/control_card_class.py|src/cards/data/cards.json|src/cards/data/scryfall_divergences.json)$'; then
        for f in $files; do if [ "$f" = src/duel/FcDiagMembers.inc ]; then python3 /workspaces/MagicDeckTester/logs/control-decks/premerge_fcd.py "$W/$f"; else python3 /workspaces/MagicDeckTester/logs/control-decks/premerge_union.py "$W/$f"; fi; git -C "$W" add "$f"; done
        if git -C "$W" -c core.editor=true cherry-pick --continue >/dev/null 2>&1; then
          python3 "$CHK" "$W" || { echo "JSON CHECK FAILED after $h"; exit 3; }
          echo "$(git -C "$W" rev-parse --short HEAD) <- $h $subj [AUTO-UNION: $(echo $files)]" | tee -a "$LOG"
          continue
        fi
        echo "auto-union continue failed at $h"; exit 4
      fi
      echo "CONFLICT at $h ($subj)"
      git -C "$W" diff --name-only --diff-filter=U
      echo "$out" | grep -E "Resolved|Staged" | head
      exit 1
    fi
    if echo "$out" | grep -qE "nothing to commit|previous cherry-pick is now empty"; then
      git -C "$W" cherry-pick --skip
      echo "EMPTY-SKIP $h $subj" | tee -a "$LOG"
      continue
    fi
    echo "$out" | tail -5
    exit 2
  fi
  # empty pick? (duplicate fix)
  if git -C "$W" diff --quiet HEAD~1 HEAD; then
    git -C "$W" reset -q --hard HEAD~1
    echo "EMPTY-SKIP $h $subj" | tee -a "$LOG"
    continue
  fi
  python3 "$CHK" "$W" || { echo "JSON CHECK FAILED after $h"; exit 3; }
  echo "$(git -C "$W" rev-parse --short HEAD) <- $h $subj" | tee -a "$LOG"
done
