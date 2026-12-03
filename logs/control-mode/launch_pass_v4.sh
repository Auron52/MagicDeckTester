#!/bin/bash
# Launch one v4 replay pass (copy of launch_pass_v3.sh: FROZEN/FREEZE -> v4 freeze 1097c7d98be3 = v3 + the hold-back clock rule; MTG_RSS_CAP_GB default 36 exported)
# ONE pooled mtg --batch at $(nproc) threads, detached, under the box lock, DONE marker = exit code.
# usage: launch_pass_v3.sh <run dir>
# The v4 cache freeze (logs/control-mode/mapping-v4/freeze.json): src tree 1097c7d98be3 (feature/control-mode a1915d1c4;
# 20f38eec3: v2 + ctrl-block-fix; Wave re-ranking + targeted/coupled loop + blocking steps 1-5), the PGO+LTO binary copied to
# build/frozen/control-mode/a732552e3641/, cards.json passed as --cards-json from the frozen copy.
# heuristic_defaults.env: THIS binary predates the baked-source-tree resolution (6529abb4a is NOT on
# feature/control-mode), so it walks up from its own dir and finds the frozen copy at $FROZEN/src/ai/data/.
# MTG_HEURISTIC_DEFAULTS_FILE is exported anyway: a later binary (with 6529abb4a) would otherwise read its BUILD
# tree's live file. This binary does not know the variable: it prints one harmless "[flags] WARNING ... not a flag
# this binary reads" line and ignores it.
# v1 launches keep using launch_pass.sh (the v1 frozen binary, fc188e216e2a).
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
R=$1
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
BIN=$FROZEN/mtg
CARDS=$FROZEN/cards.json
HDEF=$FROZEN/src/ai/data/heuristic_defaults.env
LOCK=/workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock
FREEZE=$W/logs/control-mode/mapping-v4/freeze.json
if [ ! -x $BIN ]; then echo "frozen binary $BIN missing: refusing to launch" >&2; exit 2; fi
if [ ! -f $CARDS ]; then echo "frozen cards.json $CARDS missing: refusing to launch" >&2; exit 2; fi
if [ ! -f $HDEF ]; then echo "frozen heuristic_defaults.env missing" >&2; exit 2; fi
if [ ! -f $R/manifest.json ]; then echo "$R/manifest.json missing" >&2; exit 2; fi
if [ -f $FREEZE ]; then
    want=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['binary_sha256'])" $FREEZE)
    have=$(sha256sum $BIN | cut -d' ' -f1)
    if [ "$want" != "$have" ]; then echo "binary sha $have is not the v4 freeze's $want: refusing" >&2; exit 2; fi
fi
T=$(nproc)
: ${MTG_RSS_CAP_GB:=36}; export MTG_RSS_CAP_GB
echo "binary $BIN (frozen src tree $(cat $FROZEN/SRC_TREE); HEAD:src $(git -C $W rev-parse HEAD:src); sha256 $(sha256sum $BIN | cut -c1-16); cards $(sha256sum $CARDS | cut -c1-16); heuristic_defaults $(sha256sum $HDEF | cut -c1-16); threads $T; rss_cap ${MTG_RSS_CAP_GB} GB; lock $LOCK)" > $R/launch.txt
setsid nohup bash -c 'export MTG_HEURISTIC_DEFAULTS_FILE='"$HDEF"'; flock '"$LOCK"' env -C '"$W"' '"$BIN"' --batch '"$R"'/manifest.json --cards-json '"$CARDS"' --threads '"$T"' --game-log-dir '"$R"' > '"$R"'/batch.out 2> '"$R"'/batch.err < /dev/null; echo $? > '"$R"'/DONE' > /dev/null 2>&1 < /dev/null &
PID=$!
echo $PID > $R/batch.pid
echo "pid $PID" >> $R/launch.txt
cat $R/launch.txt
