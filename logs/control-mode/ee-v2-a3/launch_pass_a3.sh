#!/bin/bash
# Launch one arm-(a3) replay pass: the v4 freeze (1097c7d98be3) with MTG_CTRL_CLOCK_SWINGS taken from the pass's
# meta.json "env" (written by control_replay.py make --ctrl-clock-swings N; wip/ctrl-followon). Copy of
# ee_replay/launch_pass_v4.sh: ONE pooled mtg --batch at $(nproc) threads, detached, under the box lock, DONE marker =
# exit code. MTG_RSS_CAP_GB default 36.
# The swings value is an ENV lever the binary reads once per process (ai/Blocking.cpp, EnvInt), never a job field, so
# this launcher refuses unless meta.json's env AND every job's stamp agree on it, and exports it to the batch.
# usage: launch_pass_a3.sh <run dir>
# Test overrides (never set them for the real run): A3_LOCK (lock file), A3_THREADS, A3_DETACH=0 (run in foreground).
set -u
F=/workspaces/MagicDeckTester/.claude/worktrees/ctrl-followon
R=$1
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
BIN=$FROZEN/mtg
CARDS=$FROZEN/cards.json
HDEF=$FROZEN/src/ai/data/heuristic_defaults.env
LOCK=${A3_LOCK:-/workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock}
FREEZE=$F/logs/control-mode/mapping-v4-a3/freeze.json
if [ ! -x $BIN ]; then echo "frozen binary $BIN missing: refusing to launch" >&2; exit 2; fi
if [ ! -f $CARDS ]; then echo "frozen cards.json $CARDS missing: refusing to launch" >&2; exit 2; fi
if [ ! -f $HDEF ]; then echo "frozen heuristic_defaults.env missing" >&2; exit 2; fi
if [ ! -f $R/manifest.json ] || [ ! -f $R/meta.json ]; then echo "$R/manifest.json or meta.json missing" >&2; exit 2; fi
want=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1]))['binary_sha256'])" $FREEZE) || exit 2
have=$(sha256sum $BIN | cut -d' ' -f1)
if [ "$want" != "$have" ]; then echo "binary sha $have is not the v4 freeze's $want: refusing" >&2; exit 2; fi
SW=$(python3 - "$R/meta.json" <<'EOF'
import json, sys
m = json.load(open(sys.argv[1]))
sw = (m.get("env") or {}).get("MTG_CTRL_CLOCK_SWINGS")
if sw is None:
    sys.exit("meta.json has no env MTG_CTRL_CLOCK_SWINGS (make without --ctrl-clock-swings?)")
want = None if sw == "2" else int(sw)
bad = [n for n, j in m["jobs"].items() if j["stamp"].get("ctrl_clock_swings") != want
       or j["stamp"].get("ctrl_block") != "rule" or j["stamp"].get("ctrl_attack") != "hold"]
if bad:
    sys.exit("%d jobs' stamps disagree with env swings %s (e.g. %s)" % (len(bad), sw, bad[0]))
print(sw)
EOF
) || { echo "swings check failed: refusing" >&2; exit 2; }
T=${A3_THREADS:-$(nproc)}
: ${MTG_RSS_CAP_GB:=36}; export MTG_RSS_CAP_GB
echo "binary $BIN (frozen src tree $(cat $FROZEN/SRC_TREE); HEAD:src $(git -C $F rev-parse HEAD:src); sha256 $(sha256sum $BIN | cut -c1-16); cards $(sha256sum $CARDS | cut -c1-16); heuristic_defaults $(sha256sum $HDEF | cut -c1-16); threads $T; rss_cap ${MTG_RSS_CAP_GB} GB; MTG_CTRL_CLOCK_SWINGS=$SW; lock $LOCK)" > $R/launch.txt
CMD='export MTG_HEURISTIC_DEFAULTS_FILE='"$HDEF"'; export MTG_CTRL_CLOCK_SWINGS='"$SW"'; flock '"$LOCK"' env -C '"$F"' '"$BIN"' --batch '"$R"'/manifest.json --cards-json '"$CARDS"' --threads '"$T"' --game-log-dir '"$R"' > '"$R"'/batch.out 2> '"$R"'/batch.err < /dev/null; echo $? > '"$R"'/DONE'
if [ "${A3_DETACH:-1}" = "0" ]; then
  bash -c "$CMD"
  echo "pid foreground" >> $R/launch.txt
  echo $$ > $R/batch.pid
else
  setsid nohup bash -c "$CMD" > /dev/null 2>&1 < /dev/null &
  PID=$!
  echo $PID > $R/batch.pid
  echo "pid $PID" >> $R/launch.txt
fi
cat $R/launch.txt
