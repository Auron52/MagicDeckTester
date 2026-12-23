#!/bin/bash
# Leaf cost probe, second attempt (v1 died on job 1: Burn's value_play depth lock refused depth 0; mkcost.py v2 sets
# ignore_play_profile). Dry parse (0 games) then the 160 games, lane 2 slots. Markers: cost.DONE (rc=...; dry=...).
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-horizon; H=$R/build/scratch/duel/horizon
mkdir -p $H/cost/logs
python3 - <<PY
import json
m=json.load(open("$H/cost_manifest.json"))
for j in m["jobs"]: j["skip_games"]=[j.get("game_index",0)]
json.dump(m,open("$H/cost_manifest_dry.json","w"))
PY
env -C $W bash $R/scripts/box_lane.sh --slots 1 -- env MTG_PGO=0 $H/bin/mtg.hz --batch $H/cost_manifest_dry.json --threads 1 \
  --cards-json $W/src/cards/data/cards.json > $H/cost/dry.out 2> $H/cost/dry.err
drc=$?
if [ $drc -ne 0 ]; then echo "rc=dry-failed dry=$drc" > $H/cost.DONE; exit 1; fi
env -C $W bash $R/scripts/box_lane.sh --slots 2 -- env MTG_PGO=0 $H/bin/mtg.hz --batch $H/cost_manifest.json --threads 2 \
  --cards-json $W/src/cards/data/cards.json > $H/cost/batch.out 2> $H/cost/batch.err
echo "rc=$? dry=0" > $H/cost.DONE
