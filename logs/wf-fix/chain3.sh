#!/usr/bin/env bash
# chain3.sh (wf-fix agent 3): ONE box-lock hold for the cut's measurements, in order: the 4-deck instruction probe
# (cut1), the 13-shape per-deck instructions (instr1), the pooled play A/B (ab3), the oracle-on Worldfire sample (oracle3).
set -u
S=/workspaces/MagicDeckTester/build/scratch/wf-fix
W=/workspaces/MagicDeckTester/.claude/worktrees/wf-fix
bash $W/logs/wf-fix/par_instr.sh $S/cut1 $S/cut1/jobs.txt
bash $W/logs/wf-fix/par_instr.sh $S/instr1 $S/instr1/jobs.txt
bash $W/logs/wf-fix/run_ab.sh $S/mtg.cut1 $S/ab2/manifest.json $S/ab3
mkdir -p $S/oracle3
cd $W && MTG_MANA_ORACLE=2 MTG_RSS_CAP_GB=38 MTG_PGO=0 $S/mtg.cut1 --batch $S/oracle/ab_manifest.json --threads "$(nproc)" > $S/oracle3/ab.out 2> $S/oracle3/ab.err
echo "rc=$?" > $S/oracle3/DONE
echo done > $S/chain3.done
