#!/bin/bash
# Collect commits on MB..TIP touching shared (non-duel-only) engine files, with evidence lines.
G="git -C /workspaces/MagicDeckTester -c gc.auto=0 -c maintenance.auto=false"
MB=1c5ab04be
TIP=${1:-origin/wip/ctl-int9}
OUT=${2:-/workspaces/MagicDeckTester/.claude/worktrees/shared-engine-list/logs/control-decks/int9_commits.txt}
EXCL='src/ai/duel/|src/duel/|src/core/ControlInject|src/core/ControlSched|src/core/CtrlPerms.h|src/core/DuelCensus.h|src/core/DuelHooks.h|src/core/DuelResponseHooks.h|src/ai/DuelDefenderModel|tools/play/duel|tools/replay/duel|test/unit/test_duel|test/unit/test_ctrl|test/unit/test_control|docs/|logs/|__pycache__|test/gt_logs|scripts/'
: > "$OUT"
for c in $($G log --reverse --format=%h $MB..$TIP -- src tools CMakeLists.txt cmake build.sh); do
  files=$($G show --name-only --format= $c | grep -E '^(src|tools|CMakeLists.txt|cmake|build.sh|test/unit)' | grep -Ev "$EXCL" | grep -v '^test/unit' | sed 's#^src/##' | tr '\n' ' ')
  [ -z "$files" ] && continue
  tests=$($G show --name-only --format= $c | grep '^test/unit' | sed 's#^test/unit/##' | tr '\n' ' ')
  duel=$($G show --name-only --format= $c | grep -Ec 'src/ai/duel/|src/duel/|ControlInject|DuelHooks|DuelResponseHooks|test_duel|test_ctrl')
  echo "== $($G log -1 --format='%h %ad %s' --date=short $c)" >> "$OUT"
  echo "   F: $files| duelfiles=$duel | T: $tests" >> "$OUT"
  $G log -1 --format=%b $c | grep -Ei 'goldfish|byte-ident|digest|GT |ground truth|default (off|on)|inert|CR [0-9]{3}|play-chang|regression|smoke' | grep -v '^Co-Authored' | head -4 | cut -c1-230 | sed 's/^/   > /' >> "$OUT"
done
grep -c '^==' "$OUT"
