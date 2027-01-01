#!/bin/bash
# FILL MODE (USER 2027-01-01): run one big pooled batch on the cores nothing else is using.
#
# usage: scripts/box_fill.sh [--cap-gb G] [--reserve-gb R] -- <mtg --batch ... --threads N>
#   --cap-gb G      the batch's own memory cap, MTG_RSS_CAP_GB (default 12)
#   --reserve-gb R  memory it must leave available on the machine before it grows (default 12)
#
# It starts beside the big run and does not take its lock: the workers run at nice 19 and each one asks before every game
# whether the machine has a core to spare (src/runner/FillGate.h; it sees every process on this kernel, builds and the other
# container included). One filler at a time. A game in flight is never stopped, so do not fill with games that run for
# hours. Its timings mean nothing; a timing run beside it goes through scripts/quiet_box.sh.
# The command may be a wrapper script, as long as the batch inherits the environment. Linux only.
set -u
cap=12; reserve=12
while [ $# -gt 0 ]; do
  case "$1" in
    --cap-gb) cap="$2"; shift 2 ;;
    --reserve-gb) reserve="$2"; shift 2 ;;
    --) shift; break ;;
    *) break ;;
  esac
done
[ $# -gt 0 ] || { echo "usage: $0 [--cap-gb G] [--reserve-gb R] -- <command...>" >&2; exit 2; }
git_common_dir=$(git -C "$(dirname -- "${BASH_SOURCE[0]}")" rev-parse --path-format=absolute --git-common-dir) \
  || { echo "box_fill: cannot locate the shared Git checkout" >&2; exit 2; }
dir="$(dirname -- "$git_common_dir")/build/scratch/lane"; mkdir -p "$dir"
exec {ffd}>"$dir/fill.lock"
flock -n "$ffd" || { echo "box_fill: another filler is running -- waiting for it" >&2; flock "$ffd"; }
echo "box_fill: $(date -u +%H:%M) cap ${cap} GB, keeps ${reserve} GB free: $*" >&2
env MTG_FILL=1 MTG_FILL_RESERVE_GB="$reserve" MTG_RSS_CAP_GB="$cap" \
    MTG_FILL_QUIET_LOCK="$dir/quiet.lock" MTG_FILL_BUSY_LOCK="$dir/fill_busy.lock" nice -n 19 "$@"
