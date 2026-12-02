#!/usr/bin/env bash
# usage: ibench.sh <bin> <tag> <N> [env assignments...]
# MTG_KEEP_BENCH=N size-7 floor rollouts (the gen's own floor rollouts, uniform over cells), run in the staged new/
# dir pinned to $CPUS (default 30,31 = 2 threads). The play-digest battery and setup run first; perf attaches only
# at the "[bench] start" marker (MTG_KEEP_BENCH_WAIT_S=3 holds the workers), so the counts are the rollouts' alone:
#   PERF=stat (default) -> instructions:u in <tag>.pstat ; PERF=rec -> call-graph profile <tag>.perf.data ; PERF=none
# Outputs: runs/<tag>.{err,out,dump.tsv,pstat|perf.data}.
set -u
bin=$1; tag=$2; n=$3; shift 3
S=/workspaces/MagicDeckTester/build/scratch/beasts-cost
out=$S/runs; mkdir -p $out
cd $S/new
echo "=== $tag start $(date -u +%FT%TZ) bin=$bin N=$n extra=$*" > $out/$tag.err
env MTG_RSS_CAP_GB=8 MTG_DECISION_WORK_X=1000 MTG_KEEP_BENCH=$n MTG_KEEP_BENCH_DUMP=$out/$tag.dump.tsv \
  MTG_KEEP_BENCH_WAIT_S=3 "$@" taskset -c ${CPUS:-30,31} \
  "$bin" decks/Beasts/Beasts.cod --cards-json src/cards/data/cards.json --gen-mulligan recommend \
  > $out/$tag.out 2>> $out/$tag.err &
pid=$!
while kill -0 $pid 2>/dev/null && ! grep -q '^\[bench\] start' $out/$tag.err; do sleep 0.2; done
case "${PERF:-stat}" in
  stat) perf stat -x, -e instructions:u -o $out/$tag.pstat -p $pid & ppid=$! ;;
  rec)  perf record -F 199 --call-graph dwarf,16384 -o $out/$tag.perf.data -p $pid 2>/dev/null & ppid=$! ;;
  *)    ppid= ;;
esac
wait $pid; rc=$?
[ -n "$ppid" ] && { kill -INT $ppid 2>/dev/null; wait $ppid; }
echo "=== $tag exit $rc $(date -u +%FT%TZ)" >> $out/$tag.err
