#!/bin/bash
# usage: runarm.sh <binary> <manifest-stem> <arm> <outdir> [perf args...]
set -u
bin=$1; stem=$2; arm=$3; out=$4; shift 4
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile
mkdir -p $out/wins
source $S/$stem-$arm.env
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim
if [ $# -gt 0 ]; then
  /usr/local/bin/perf record "$@" -o $out/perf.data -- $bin --batch $S/$stem-$arm.json --threads ${THREADS:-2} --game-log-dir $out/wins > $out/batch.out 2> $out/batch.err
else
  $bin --batch $S/$stem-$arm.json --threads ${THREADS:-2} --game-log-dir $out/wins > $out/batch.out 2> $out/batch.err
fi
echo "exit=$?" > $out/DONE
