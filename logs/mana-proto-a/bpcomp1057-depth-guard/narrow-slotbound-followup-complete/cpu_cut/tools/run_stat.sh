#!/bin/bash
# usage: run_stat.sh <binary> <manifest-stem> <arm> <outdir>
# One arm of a profile subset under perf stat (user-space instructions + cycles), 2 threads, from the cpu-cut worktree.
set -u
bin=$1; stem=$2; arm=$3; out=$4
P=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile
mkdir -p $out/wins
source $P/$stem-$arm.env
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-cpu-cut
/usr/local/bin/perf stat -e instructions:u -e cycles:u -x, -o $out/stat.txt -- \
  $bin --batch $P/$stem-$arm.json --threads 2 --game-log-dir $out/wins > $out/batch.out 2> $out/batch.err
echo "exit=$?" > $out/DONE
