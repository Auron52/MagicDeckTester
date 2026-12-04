# Per-game trajectory trace (MTG_NONCONV_TRACE_SEED): one single-game process per game, 2 at a time on
# cores 4/5. Writes <out>/<tag>_gi<gi>.err (the [traj] lines = the search's committed win turn at every
# real pre-combat decision) and a summary TSV. Usage:
#   traj.py BIN DEPTH BUDGET SEEDBASE GI_FROM GI_TO OUTDIR TAG [ENV=V ...]
import os, subprocess, sys, re
from concurrent.futures import ThreadPoolExecutor
BIN, DEPTH, BUDGET, BASE, G0, G1, OUT, TAG = sys.argv[1:9]
EXTRA_ENV = dict(kv.split('=', 1) for kv in sys.argv[9:])
ROOT = '/workspaces/MagicDeckTester2/.claude/worktrees/keepmana'
DECK = ROOT + '/decks/Keep Mana/Keep Mana.cod'; PROF = ROOT + '/decks/Keep Mana/Keep Mana.profile.json'
os.makedirs(OUT, exist_ok=True)
CORES = ['1', '2', '3', '4', '5']
def run(gi):
    seed = int(BASE) + gi
    env = dict(os.environ); env.update(EXTRA_ENV)
    env['MTG_NONCONV_TRACE_SEED'] = str(seed); env.setdefault('MTG_BOTTOM_ROLLOUTS', '0')
    core = '1-5'
    argv = ['taskset', '-c', core, BIN, DECK, '--profile', PROF, '--depth', DEPTH, '--budget-ms', BUDGET,
            '--seed', str(seed), '--game-index', str(gi), '--games', '1', '--threads', '1']
    p = subprocess.run(argv, capture_output=True, text=True, env=env, cwd=ROOT)
    open(os.path.join(OUT, '%s_gi%d.err' % (TAG, gi)), 'w').write(p.stderr + '\n#STDOUT\n' + p.stdout)
    m = re.search(r'avg \(turns\)\s*:\s*([0-9.]+)', p.stdout)
    return gi, (float(m.group(1)) if m else None)
with ThreadPoolExecutor(len(CORES)) as ex:
    res = sorted(ex.map(run, range(int(G0), int(G1) + 1)))
with open(os.path.join(OUT, TAG + '.tsv'), 'w') as f:
    for gi, wt in res: f.write('%d\t%s\n' % (gi, wt))
open(os.path.join(OUT, TAG + '.DONE'), 'w').write('done\n')
