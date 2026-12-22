#!/bin/bash
H=/workspaces/MagicDeckTester/build/scratch/duel/horizon
until [ -e $H/build.DONE ]; do sleep 60; done
grep -q "rc=0" $H/build.DONE || { echo "build failed" > $H/CHAIN.STOPPED; exit 1; }
bash $H/after_build.sh &
until [ -e $H/dry.DONE ]; do sleep 60; done
grep -q "rc=0" $H/dry.DONE || { echo "dry parse failed" > $H/CHAIN.STOPPED; exit 1; }
bash $H/run_hz.sh
wait
