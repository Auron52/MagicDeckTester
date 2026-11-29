#!/usr/bin/env bash
# instr.sh <outdir> <arm>=<binary>:<on|off> ... -- per-deck instructions:u of the wf-fix levers (wf-fix agent 3, 2026-11-29).
# One `perf stat -e instructions:u` process per (shape, arm), all threads, run ONE AT A TIME (one big process). Shapes are
# the play A/B's (ab2 manifest): every deck at its play block, seeds 34000000+gi, game_index gi, N games (WF 2x, 2HG 1x).
# Run under flock build/scratch/claude_box.lock. Output: <outdir>/<shape>.<arm>.stat (+ .out with the digest). DONE marker.
set -u
out=$1; shift
N=${N:-100}
mkdir -p "$out"
cd /workspaces/MagicDeckTester/.claude/worktrees/wf-fix
python3 - "$out" "$N" <<'EOF'
import json, sys
out, n = sys.argv[1], int(sys.argv[2])
m = json.load(open('/workspaces/MagicDeckTester/build/scratch/wf-fix/ab2/manifest.json'))
L = ['MTG_LINE_KEEP_SEQ_WALK', 'MTG_CONT_LINE_KEEP', 'MTG_CONT_LINE_SEQ', 'MTG_LINE_SEQ_ORDER', 'MTG_LINE_SEQ_KEEP_MAKER']
seen = {}
for j in m['jobs']:
    t = j['name'].split('__')[1]
    if t not in seen:
        seen[t] = j
for t, j in seen.items():
    g = 2 * n if t == 'worldfireplay' else n
    for arm, on in (('on', True), ('off', False)):
        jobs = []
        for off in range(0, g, 25):
            k = {x: j[x] for x in j if x in ('deck', 'profile', 'starting_life', 'opponent_heads')}
            k.update({"name": f"{arm}__{t}__o{off}", "games": min(25, g - off), "seed": 34000000 + off, "game_index": off,
                      "flags": {x: on for x in L}})
            jobs.append(k)
        json.dump({"jobs": jobs}, open(f"{out}/{t}.{arm}.json", 'w'))
print(' '.join(seen))
EOF
shapes=$(cd "$out" && ls *.on.json | sed 's/\.on\.json$//')
for s in $shapes; do
  for spec in "$@"; do
    arm=${spec%%=*}; rest=${spec#*=}; bin=${rest%%:*}; fl=${rest##*:}
    MTG_PGO=0 MTG_RSS_CAP_GB=38 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 \
      perf stat -x, -e instructions:u -o "$out/$s.$arm.stat" "$bin" --batch "$out/$s.$fl.json" --threads "$(nproc)" \
      > "$out/$s.$arm.out" 2> "$out/$s.$arm.err"
    echo "$s $arm rc=$? $(grep instructions "$out/$s.$arm.stat" | cut -d, -f1)" >> "$out/progress.txt"
  done
done
echo done > "$out/DONE"
