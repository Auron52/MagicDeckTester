#!/bin/bash
# usage: rec_arm.sh <binary> <stem> <arm> <outdir> : flat instructions:u sampling
set -u
bin=$1; stem=$2; arm=$3; out=$4
P=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile
mkdir -p $out/wins
source $P/$stem-$arm.env
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-cpu-cut
/usr/local/bin/perf record -e instructions:u -c 2000003 -o $out/perf.data -- $bin --batch $P/$stem-$arm.json --threads 2 --game-log-dir $out/wins > $out/batch.out 2> $out/batch.err
/usr/local/bin/perf report -i $out/perf.data --no-children --sort sym --stdio > $out/sym.txt 2>/dev/null
echo "exit=$?" > $out/DONE
