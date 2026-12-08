#!/bin/bash
# Pooled re-run after the bank-after-dump fix (1f1a23b8c). bin/mtg.fix2 = edge-win fix + bank fix.
cd /workspaces/MagicDeckTester/.claude/worktrees/maze-sparse-rc
S=/workspaces/MagicDeckTester/build/scratch/maze-sparse-rc
B=$S/bin/mtg.fix2
$B --batch $S/fix2.manifest.json --threads 2 --game-log-dir $S/fix2.wins > $S/fix2.log 2> $S/fix2.err; echo $? > $S/fix2.rc
MTG_CROSSING_EDGE_WIN=0 $B --batch $S/fix1sparse.manifest.json --threads 2 --game-log-dir $S/fix1.wins > $S/fix1.log 2> $S/fix1.err; echo $? > $S/fix1.rc
for t in fix2 fix1; do python3 $S/fixcmp3.py $t fix2 > $S/cmp_$t.txt 2>&1; done
python3 - <<'PY'
import json
S='/workspaces/MagicDeckTester/build/scratch/maze-sparse-rc'
jobs=json.load(open(f'{S}/fix2.rec.manifest.json'))['jobs']
for j in json.load(open(f'{S}/fix1.rec.manifest.json'))['jobs']:
    j['flags_env_edge_win_0']=True; jobs.append(j)
json.dump({'jobs':[j for j in jobs if 'flags_env_edge_win_0' not in j]},open(f'{S}/rec_fix2.manifest.json','w'),indent=1)
json.dump({'jobs':[{k:v for k,v in j.items() if k!='flags_env_edge_win_0'} for j in jobs if 'flags_env_edge_win_0' in j]},open(f'{S}/rec_fix1.manifest.json','w'),indent=1)
PY
$B --batch $S/rec_fix2.manifest.json --threads 2 --game-log-dir $S/rec_fix2.wins > $S/rec_fix2.log 2> $S/rec_fix2.err
MTG_CROSSING_EDGE_WIN=0 $B --batch $S/rec_fix1.manifest.json --threads 2 --game-log-dir $S/rec_fix1.wins > $S/rec_fix1.log 2> $S/rec_fix1.err
touch $S/run32.DONE
