"""perf profile of A's per-unit CPU overhead: Goblins 1501410 at d8/b0, each arm alone in one small-lane slot.

recover1019-a measured 108 s (A) vs 45 s (original) thread CPU for 58,726 vs 58,724 units. Records
perf (user space, call graphs via frame-pointer-less --call-graph=lbr unavailable -> dwarf is huge, so
flat + caller info via -g fp) on the frozen i129 PGO binary (has .symtab). Output S8/perf1020/<arm>.
"""
from pathlib import Path
import json, os, subprocess, sys
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
# usage: perf1020.py <arm>                     -> Goblins 1501410 d8/b0 (recover1019-a job)
#        perf1020.py <arm> <deck> <gi> play    -> one fresh1017 game at its play settings (manifest template)
arm = sys.argv[1]
if len(sys.argv) > 2:
    deck, gi = sys.argv[2], int(sys.argv[3])
    d = s8 / 'perf1020' / f'{deck}_{gi}_play' / arm
    src = json.loads((s8 / 'fresh1017' / 'manifest.json').read_text())['jobs']
    t = next(j for j in src if j['name'].startswith(f'{arm}__{deck}_fresh_c'))
    t = json.loads(json.dumps(t))
    t.update(name=f'{arm}__{deck}_{gi}_play', games=1, seed=gi, game_index=gi)
    job = [t]
else:
    d = s8 / 'perf1020' / arm
    src = json.loads((s8 / 'recover1019-a' / 'manifest.json').read_text())['jobs']
    job = [j for j in src if j['name'] == f'{arm}__Goblins_1501410_d8b0']
d.mkdir(parents=True)
(d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=job), indent=2) + '\n')
env = dict(os.environ, MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
for k in list(env):
    if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
        env.pop(k)
with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
    rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--', 'perf', 'record', '-F', '499',
                          '-g', '-o', str(d / 'perf.data'), str(s8 / 'mtg-i129-pgo'), '--batch', str(d / 'manifest.json'),
                          '--threads', '1', '--game-log-dir', str(d / 'wins')], cwd=root, env=env, stdout=out, stderr=err)
print(arm, 'exit', rc)
