#!/bin/bash
# After the lane build: freeze the binary, dry-parse the census manifest (0 games), then run the playout-leaf cost probe
# (160 depth-0 games) in the small-job lane (2 slots). Markers: frozen.DONE, dry.DONE, cost.DONE.
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-horizon; H=$R/build/scratch/duel/horizon
mkdir -p $H/bin $H/dry $H/cost/logs
cp "$(readlink -f $W/build/Release/mtg)" $H/bin/mtg.hz && git -C $W rev-parse HEAD > $H/bin/mtg.hz.commit && git -C $W diff --stat >> $H/bin/mtg.hz.commit
echo ok > $H/frozen.DONE
python3 - <<EOF
import json
m=json.load(open("$H/hz_manifest.json"))
for j in m["jobs"]: j["skip_games"]=[j["game_index"]]
json.dump(m,open("$H/hz_manifest_dry.json","w"))
EOF
env -C $W bash $R/scripts/box_lane.sh --slots 1 -- env MTG_PGO=0 $H/bin/mtg.hz --batch $H/hz_manifest_dry.json --threads 1 \
  --cards-json $W/src/cards/data/cards.json > $H/dry/out.txt 2> $H/dry/err.txt
echo "rc=$?" > $H/dry.DONE
env -C $W bash $R/scripts/box_lane.sh --slots 2 -- env MTG_PGO=0 $H/bin/mtg.hz --batch $H/cost_manifest.json --threads 2 \
  --cards-json $W/src/cards/data/cards.json > $H/cost/batch.out 2> $H/cost/batch.err
echo "rc=$?" > $H/cost.DONE
