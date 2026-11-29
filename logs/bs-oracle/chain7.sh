#!/bin/bash
# chain7: build mtg + mtg-test (retain = play byte admission), unit cases, g263 + g5 T5 m1 probes, BS20 lf vs pa
# (pa at 2 threads and at 1 thread, HEAVY=1: the determinism pair), other decks lf vs pa. DONE $S/chain7.DONE
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
L=/workspaces/MagicDeckTester/.claude/worktrees/bs-oracle/logs/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
sleep 200
flock /workspaces/MagicDeckTester/build/scratch/claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-test > $S/build-pa.log 2>&1
rc=$?; echo "rc=$rc" > $S/bld7.DONE
[ $rc = 0 ] || { echo "build failed" > $S/chain7.DONE; exit 1; }
cp build/Release/mtg $S/mtg.pa
bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- build/Release/mtg-test -tc='mana oracle: the retained continuation cache*,mana oracle: the fast Pareto*' > $S/unit7_new.log 2>&1
echo "new rc=$?" >> $S/unit7_new.log
cat > $S/c7a.sh <<'EOS'
#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
P3_GAMES=g263 bash $S/p3arm.sh $S/mtg.pa qp
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=5 MTG_MANA_ORACLE_ONLY_MENU=32 MTG_MANA_ORACLE_HEAVY=1 \
  perf stat -x, -e instructions:u,task-clock -o $S/qp_g5.perf $S/mtg.pa --batch $S/m5.json --threads 1 > $S/qp_g5.out 2> >(grep -E "DECISION-COST|^=== MANA ORACLE:" > $S/qp_g5.err)
EOS
bash scripts/box_lane.sh --slots 1 --cap-gb 8 -- bash $S/c7a.sh > $S/lane_c7a.log 2>&1
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash $S/armp.sh $S/mtg.lf 2 $S/mbs20.json plf_bs > $S/lane_plf.log 2>&1
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash $S/armp.sh $S/mtg.pa 2 $S/mbs20.json ppa_bs MTG_MANA_ORACLE_HEAVY=1 > $S/lane_ppa.log 2>&1 &
P1=$!
sleep 60
bash scripts/box_lane.sh --slots 1 --cap-gb 8 -- bash $S/armp1.sh $S/mtg.pa 2 $S/mbs20.json ppa1_bs MTG_MANA_ORACLE_HEAVY=1 > $S/lane_ppa1.log 2>&1 &
P2=$!
wait $P1 $P2
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash $S/armp.sh $S/mtg.lf 2 $S/mother.json plf_other > $S/lane_plfo.log 2>&1
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash $S/armp.sh $S/mtg.pa 2 $S/mother.json ppa_other > $S/lane_ppao.log 2>&1
python3 $L/cmp.py plf_bs ppa_bs > $L/cmp_bs20_pa.txt 2>&1
python3 $L/cmp.py ppa_bs ppa1_bs > $L/cmp_bs20_pa_threads.txt 2>&1
python3 $L/cmp.py plf_other ppa_other > $L/cmp_other_pa.txt 2>&1
echo done > $S/chain7.DONE
