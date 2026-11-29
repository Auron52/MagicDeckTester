#!/usr/bin/env bash
# chain5.sh (wf-fix agent 4): ONE box-lock hold, in order: the 13-shape per-deck instructions + the Extra Turns
# bound-on/off exactness and cache-verify jobs (instr5), the pooled play A/B (ab5), the oracle-on sample (oracle5).
# Binary mtg.cut4 = the walk's bound + MTG_MANA_CACHE_LENS_KEY. Run: flock build/scratch/claude_box.lock bash chain5.sh
set -u
S=/workspaces/MagicDeckTester/build/scratch/wf-fix
W=/workspaces/MagicDeckTester/.claude/worktrees/wf-fix
B=$S/mtg.cut4
bash $W/logs/wf-fix/par_instr.sh $S/instr5 $S/instr5/jobs.txt
bash $W/logs/wf-fix/run_ab.sh $B $S/ab2/manifest.json $S/ab5
mkdir -p $S/oracle5
cd $W && MTG_MANA_ORACLE=2 MTG_RSS_CAP_GB=38 MTG_PGO=0 $B --batch $S/oracle/ab_manifest.json --threads "$(nproc)" > $S/oracle5/ab.out 2> $S/oracle5/ab.err
echo "rc=$?" > $S/oracle5/DONE
echo done > $S/chain5.done
