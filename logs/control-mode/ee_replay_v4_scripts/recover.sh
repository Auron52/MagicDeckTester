#!/bin/bash
# recover.sh <N> <why>: after a STOPPED pass N, split the pooled run per arm and ingest each arm's finished jobs
# ("INCOMPLETE run" expected), then move STOPPED aside. Does NOT relaunch the chain or the a3 waiter.
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
R=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4
N=$1; WHY=$2
python3 $R/pool.py split $R $N a b c >> $R/chain.log 2>&1
for arm in a b c; do
  res=$(env -C $W python3 scripts/control_replay.py ingest $R/${arm}_pass$N --mapping-dir logs/control-mode/mapping-v4 --consumers "Enchanted Evening" 2>&1 | tail -1)
  echo "$(date -u +%FT%TZ) pass$N arm $arm partial ingest (recover.sh): $res" >> $R/chain.log
  echo "$res" > $R/${arm}_pass$N/INGESTED_PARTIAL
done
mv $R/STOPPED $R/STOPPED.pass$N-$WHY
echo "$(date -u +%FT%TZ) recover.sh pass$N done; STOPPED -> STOPPED.pass$N-$WHY" >> $R/chain.log
echo RECOVERED > $R/RECOVERED.pass$N
