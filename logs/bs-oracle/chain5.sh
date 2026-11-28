#!/bin/bash
# final measurement chain on mtg.fin (282153f33): 20-game Blood Sun set, Dragonstorm + Prevent Damage set, and the
# 7-game capped sample twice (2 threads in a 2-slot lane job, 1 thread in a 1-slot lane job, at the same time: two loads)
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
L=/workspaces/MagicDeckTester/.claude/worktrees/bs-oracle/logs/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
until [ -f $S/stage4.DONE ] && [ -f $S/units4.DONE ]; do sleep 30; done
bash $S/bld.sh fin
grep -q "rc=0" $S/bld_fin.DONE || { echo "build failed" > $S/chain5.DONE; exit 1; }
cat > $S/fin_sets.sh <<'EOS'
#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
bash $S/arm.sh $S/mtg.fin 2 $S/mbs20.json fin_bs
bash $S/arm.sh $S/mtg.fin 2 $S/mother.json fin_other
bash $S/arm.sh $S/mtg.fin 2 $S/mdc7.json fin_dc_a MTG_MANA_ORACLE_HEAVY=1
echo done > $S/fin_sets.DONE
EOS
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash $S/fin_sets.sh > $S/lane_fin_sets.log 2>&1 &
P1=$!
sleep 60
bash scripts/box_lane.sh --slots 1 --cap-gb 8 -- bash $S/arm1.sh $S/mtg.fin 2 $S/mdc7.json fin_dc_b MTG_MANA_ORACLE_HEAVY=1 > $S/lane_fin_b.log 2>&1 &
P2=$!
wait $P1 $P2
python3 $L/cmp.py lf_bs fin_bs > $L/cmp_bs20_fin.txt 2>&1
python3 $L/cmp.py lf_other fin_other > $L/cmp_other_fin.txt 2>&1
python3 $L/cmpdec.py lf_dc fin_dc_a > $L/cmpdec_lf_fin.txt 2>&1
python3 $L/cmpdec.py fin_dc_a fin_dc_b > $L/cmpdec_fin_ab.txt 2>&1
python3 $L/sumpriced.py fin_other > $L/priced_other_fin.txt 2>&1
echo done > $S/chain5.DONE
