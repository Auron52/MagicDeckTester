#!/bin/bash
# Run a TIMING measurement with fill mode (scripts/box_fill.sh) out of the way: the filler stops taking games within a
# second, this waits for the ones it has in flight, runs the command, and the filler resumes when it ends.
# It does not stop anything else: check the load yourself.
# usage: scripts/quiet_box.sh -- <command...>
set -u
[ "${1:-}" = "--" ] && shift
[ $# -gt 0 ] || { echo "usage: $0 -- <command...>" >&2; exit 2; }
git_common_dir=$(git -C "$(dirname -- "${BASH_SOURCE[0]}")" rev-parse --path-format=absolute --git-common-dir) \
  || { echo "quiet_box: cannot locate the shared Git checkout" >&2; exit 2; }
dir="$(dirname -- "$git_common_dir")/build/scratch/lane"; mkdir -p "$dir"
exec {q}>"$dir/quiet.lock"; flock "$q"
exec {b}>"$dir/fill_busy.lock"
flock -n "$b" || { echo "quiet_box: waiting for the filler's games in flight" >&2; flock "$b"; }
"$@"
