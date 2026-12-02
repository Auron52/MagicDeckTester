#!/usr/bin/env bash
# usage: replay_cg.sh <bin> <workdir> <list> <tag>  -- logged-seed replay, dwarf call graph, route stats, CPUs 30,31
set -u
bin=$1; wd=$2; list=$3; tag=$4
out=/workspaces/MagicDeckTester/build/scratch/beasts-cost/runs; mkdir -p $out
cd "$wd"
echo "=== $tag start $(date -u +%FT%TZ) bin=$bin list=$list" > $out/$tag.err
env MTG_KEEP_REPLAY_LIST=$list MTG_KEEP_REPLAY_LOGGED_SEED=1 MTG_ROLLOUT_STATS=1 MTG_ANY_FILTER_ROUTE_STATS=1 \
  taskset -c 30,31 perf record -F 199 --call-graph dwarf,16384 -o $out/$tag.perf.data -- "$bin" decks/Beasts/Beasts.cod --cards-json src/cards/data/cards.json --gen-mulligan recommend \
  >> $out/$tag.out 2>> $out/$tag.err
echo "=== $tag exit $? $(date -u +%FT%TZ)" >> $out/$tag.err
