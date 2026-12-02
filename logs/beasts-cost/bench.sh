#!/usr/bin/env bash
# usage: bench.sh <bin> <workdir> <N> <X> <tag> [extra env assignments...]
# Size-7 floor-rollout bench (MTG_KEEP_BENCH) pinned to CPUs 30,31 (one physical core, 2 threads).
set -u
bin=$1; wd=$2; n=$3; x=$4; tag=$5; shift 5
out=/workspaces/MagicDeckTester/build/scratch/beasts-cost/runs; mkdir -p $out
cd "$wd"
echo "=== $tag start $(date -u +%FT%TZ) bin=$bin N=$n X=$x extra=$*" > $out/$tag.err
env MTG_KEEP_BENCH=$n MTG_KEEP_BENCH_DUMP=$out/$tag.dump.tsv MTG_DECISION_WORK_X=$x "$@" \
  taskset -c 30,31 "$bin" decks/Beasts/Beasts.cod --cards-json src/cards/data/cards.json --gen-mulligan recommend \
  >> $out/$tag.out 2>> $out/$tag.err
echo "=== $tag exit $? $(date -u +%FT%TZ)" >> $out/$tag.err
