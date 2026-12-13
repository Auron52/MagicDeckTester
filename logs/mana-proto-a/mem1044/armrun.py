#!/usr/bin/env python3
"""mem1044: one small-lane RSS-trajectory run of ONE arm of fresh1036's jobs.

usage: armrun.py <name> <arm: old|trial> <binary> <chunks> <threads> [extra ENV=V ...]
Writes S8/mem1044/<name>/{manifest.json,batch.out,batch.err,rss.tsv,DONE}. The jobs are fresh1036's
<arm>__ jobs for chunks c0..c<chunks-1> of every deck, ordered chunk-major (deck interleaved), so a
worker sees every deck early and keeps meeting new boards. RSS is sampled every 20 s from /proc.
Run it inside the small lane: bash scripts/box_lane.sh --slots <threads> --cap-gb G -- python3 armrun.py ...
"""
import json, os, subprocess, sys, time, re
from pathlib import Path
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
ROOT = Path(__file__).resolve().parents[3]
name, arm, binary, chunks, threads = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
extra = dict(kv.split('=', 1) for kv in sys.argv[6:])
out = S8 / 'mem1044' / name
out.mkdir(parents=True, exist_ok=True)
m = json.load(open(S8 / 'fresh1036' / 'manifest.json'))
jobs = [j for j in m['jobs'] if j['name'].startswith(arm + '__')]
def chunk(j): return int(re.search(r'_c(\d+)$', j['name']).group(1))
sel = sorted([j for j in jobs if chunk(j) < chunks], key=lambda j: (chunk(j), j['name']))
man = dict(m); man['jobs'] = sel
(out / 'manifest.json').write_text(json.dumps(man, indent=1))
env = dict(os.environ, MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
for k in list(env):
    if k.startswith(('MTG_MANA_', 'MTG_AUGMENT_', 'MTG_P16', 'MTG_P17')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
        env.pop(k)
for k in ['MTG_AA_HOLD_EARLY_LIFE', 'MTG_EDF_HOLD_EARLY_UNTAPPERS', 'MTG_FLUCT_HOLLOW_FIRST',
          'MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO']:
    env.pop(k, None)
env.update(extra)
env.setdefault('MTG_BATCH_HEARTBEAT_MS', '60000')
(out / 'cmd.json').write_text(json.dumps(dict(binary=binary, games=sum(j['games'] for j in sel), jobs=len(sel),
                                              threads=threads, extra=extra, rss_cap=env.get('MTG_RSS_CAP_GB'))))
t0 = time.time()
with (out / 'batch.out').open('w') as o, (out / 'batch.err').open('w') as e, (out / 'rss.tsv').open('w') as r:
    p = subprocess.Popen([binary, '--batch', str(out / 'manifest.json'), '--threads', str(threads),
                          '--game-log-dir', str(out / 'wins')], stdout=o, stderr=e, env=env, cwd=str(ROOT))
    r.write('t_s\trss_kb\tdone_lines\n')
    while p.poll() is None:
        try:
            rss = int(re.search(r'VmRSS:\s+(\d+)', Path(f'/proc/{p.pid}/status').read_text()).group(1))
        except Exception:
            rss = -1
        try:
            n = sum(1 for _ in open(out / 'batch.out'))
        except Exception:
            n = -1
        r.write(f'{time.time()-t0:.0f}\t{rss}\t{n}\n'); r.flush()
        time.sleep(20)
    rc = p.returncode
(out / 'DONE').write_text(f'rc={rc} wall_s={time.time()-t0:.0f}\n')
print('rc', rc)
