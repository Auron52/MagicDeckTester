"""freshN: fresh1017 parameterised (FRESH_NAME, FRESH_SEED, FRESH_CHUNKS, FRESH_DECKS) for confirmatory re-measures on
further unused seed ranges. Same arms, flags and fixed policy as fresh1017. fresh1017 rationale follows.
Why: every population result through whole798 replays seeds 1060000-1060999 (and 1199xxx for
8 families), which development has been diagnosing for weeks. The remaining "failing" decks are each
one game in 1000. USER 2026-11-24: a worse deck that is only worse on specific seeds is noise, and the
evidence for that is a re-measure on fresh seeds. This run is that re-measure, for every deck, on the
canonical production binary (i129 PGO, engine adb758cff, src tree 05d13aa2).

Arms are whole798's reused_standard old/trial job templates (each deck's profile attached = play
settings). Fixed policy: every non-A policy flag (AA/EDF holds, Fluctuator Hollow-first) is at its
default (off) on BOTH arms. Trial = A core flags + the three augment levers, exactly as whole798/EDF957.
Seeds 1500000.. are unused anywhere in the mana-proto-a history. 200 ten-game chunks per arm per
deck, arm order alternating by chunk for a balanced CPU comparison. One pooled batch.
"""
from pathlib import Path
import datetime, hashlib, json, os, subprocess, sys

root = Path(os.environ.get('FRESH_ROOT', '/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a'))
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
outdir = s8 / os.environ['FRESH_NAME']
outdir.mkdir()
# FRESH_BINARY / FRESH_BINARY_SHA / FRESH_SRC_TREE / FRESH_SRC_COMMIT: a later frozen build (default: canonical i129).
binary = Path(os.environ.get('FRESH_BINARY', str(s8 / 'mtg-i129-pgo')))
SHA = os.environ.get('FRESH_BINARY_SHA', '590ebeb95ec0320a0dada4394b77bda6fc2aab008fb2ed9b7e9f812b3a037480')
assert hashlib.sha256(binary.read_bytes()).hexdigest() == SHA
src_tree = subprocess.check_output(['git', '-C', str(root), 'rev-parse', 'HEAD:src'], text=True).strip()
assert src_tree == os.environ.get('FRESH_SRC_TREE', '05d13aa249401592b75f83181f08d1891bbc930e'), src_tree
assert subprocess.check_output(['git', '-C', str(root), 'status', '--porcelain', '--', 'src', 'decks'], text=True) == ''

prior = json.loads((s8 / 'whole798' / 'manifest.json').read_text())['jobs']
tmpl = {}
for j in prior:
    arm, rest = j['name'].split('__', 1)
    group = rest.rsplit('_c', 1)[0]
    if not group.endswith('_reused_standard') or arm not in ('old', 'trial'):
        continue
    deck = group[:-len('_reused_standard')]
    tmpl.setdefault(deck, {})[arm] = j
assert len(tmpl) == 69 and all(set(v) == {'old', 'trial'} for v in tmpl.values())

POLICY = ['MTG_AA_HOLD_EARLY_LIFE', 'MTG_EDF_HOLD_EARLY_UNTAPPERS', 'MTG_FLUCT_HOLLOW_FIRST']
A_ON = ['MTG_MANA_SOLVER_AUGMENT', 'MTG_MANA_PLAN_CERT', 'MTG_MANA_IDEAL_ORDER', 'MTG_MANA_NATIVE_TAIL',
        'MTG_AUGMENT_LAZY_CAND_RESET', 'MTG_AUGMENT_NO_PLAN_PRICE', 'MTG_AUGMENT_NONBINDING_BOUND']
SEED, CHUNKS, PER = int(os.environ['FRESH_SEED']), int(os.environ.get('FRESH_CHUNKS', 200)), 10
ONLY = os.environ.get('FRESH_DECKS', '').split(',') if os.environ.get('FRESH_DECKS') else None
jumbo_budget = os.environ.get('FRESH_JUMBO_BUDGET_MS')
if jumbo_budget is not None:
    jumbo_budget = int(jumbo_budget)
    assert jumbo_budget > 0 and (ONLY is None or 'JumboCactuar' in ONLY)
jobs = []
for di, deck in enumerate(sorted(d for d in tmpl if ONLY is None or d in ONLY)):
    arms = {}
    for arm in ('old', 'trial'):
        j = json.loads(json.dumps(tmpl[deck][arm]))
        for k in POLICY:
            j['flags'].pop(k, None)
        for k in A_ON:
            if arm == 'trial':
                j['flags'][k] = True
            else:
                j['flags'].pop(k, None)
                assert not j['flags'].get(k)
        assert j['flags'].get('MTG_MANA_SOLVER_PLAY') in (None, False)
        assert j['flags'].get('MTG_MANA_SOLVER_AUGMENT_EXT') in (None, False)
        arms[arm] = j
    assert {k: v for k, v in arms['old']['flags'].items() if v} == {}, (deck, arms['old']['flags'])
    for c in range(CHUNKS):
        order = ('old', 'trial') if (c + di) % 2 == 0 else ('trial', 'old')
        for arm in order:
            j = json.loads(json.dumps(arms[arm]))
            j.update(name=f'{arm}__{deck}_fresh_c{c}', games=PER, seed=SEED + PER * c,
                     game_index=SEED + PER * c, starting_life=20, opponent_heads=1, max_turns=8,
                     same_seed_inflight=0)
            if deck == 'JumboCactuar' and jumbo_budget is not None:
                assert 'budget_ms' not in j
                j['budget_ms'] = jumbo_budget  # comparison-only override, explicitly named in FRESH_SCOPE
            jobs.append(j)
assert len(jobs) == (69 if ONLY is None else len(ONLY)) * 2 * CHUNKS
manifest = outdir / 'manifest.json'
manifest.write_text(json.dumps(dict(same_seed_inflight=0, jobs=jobs), indent=2) + '\n')
if os.environ.get('FRESH_EXPECT_MANIFEST_SHA'):
    assert hashlib.sha256(manifest.read_bytes()).hexdigest() == os.environ['FRESH_EXPECT_MANIFEST_SHA']

inputs = [root / 'src/cards/data/cards.json', root / 'src/ai/data/heuristic_defaults.env']
for p in {j['deck'] for j in jobs}:
    inputs.extend(f for f in (root / p).parent.iterdir() if f.is_file())
nproc = len(os.sched_getaffinity(0))
workers = int(os.environ.get('FRESH_WORKERS', nproc))
cap = os.environ.get('FRESH_RSS_CAP_GB', '40')
meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
            driver_pid=os.getpid(), binary=str(binary), binary_sha256=SHA,
            source_commit=os.environ.get('FRESH_SRC_COMMIT', 'adb758cff117e2cec0286e27b4b67bc3f47f13b0'), source_tree=src_tree,
            nproc=nproc, workers=workers, rss_cap_gb=float(cap), jobs=len(jobs), games=sum(j['games'] for j in jobs),
            seed_base=SEED, games_per_arm=CHUNKS * PER, decks=sorted(d for d in tmpl if ONLY is None or d in ONLY),
            inputs={str(f.relative_to(root)): hashlib.sha256(f.read_bytes()).hexdigest() for f in inputs},
            scope=os.environ.get('FRESH_SCOPE',
                f'FRESH held-out seeds {SEED}-{SEED + CHUNKS * PER - 1}, decks {ONLY or 69}, original vs A (core+3 levers), fixed default '
                'policies both arms, play settings via profile, max_turns 8. One pooled PGO batch. '
                'No adoption/default/GT/ledger change.'),
            shared_engine_flags={k: os.environ[k] for k in ('MTG_BP_DEV_SEQ_ALL', 'MTG_DVS_DEFER_DEPTH_GUARD') if k in os.environ},
            budget_overrides={'JumboCactuar': jumbo_budget} if jumbo_budget is not None else {},
            adoption=False)


def save():
    p = outdir / 'meta.tmp'
    p.write_text(json.dumps(meta, indent=2) + '\n')
    p.replace(outdir / 'meta.json')


save()
if os.environ.get('FRESH_PREP_ONLY') == '1':
    meta.update(status='PREPARED', prepared_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
    save()
    print('fresh manifest prepared; engine not launched', flush=True)
    sys.exit(0)
env = dict(os.environ, MTG_RSS_CAP_GB=cap, MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
for k in list(env):
    if k.startswith(('MTG_MANA_', 'MTG_AUGMENT_', 'MTG_P16', 'MTG_P17')) and k not in ('MTG_MANA_SOLVER_PLAY_STATS',):
        env.pop(k)
for k in POLICY + ['MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO']:
    env.pop(k, None)
try:
    with (outdir / 'batch.out').open('w') as out, (outdir / 'batch.err').open('w') as err:
        p = subprocess.Popen(['bash', str(root / 'scripts/heavy_run.sh'), str(binary), '--batch', str(manifest),
                              '--threads', str(workers), '--game-log-dir', str(outdir / 'wins')],
                             stdout=out, stderr=err, env=env)
        meta['engine_pid'] = p.pid
        save()
        rc = p.wait()
    meta['engine_own_exit'] = rc
    save()
    assert rc == 0, rc
    for f, h in meta['inputs'].items():
        assert hashlib.sha256((root / f).read_bytes()).hexdigest() == h, f
    meta.update(status='ENGINE_COMPLETE', completed_engine_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
    save()
    print('fresh1017 engine own0; analysis owed', flush=True)
except BaseException as e:
    meta.update(status='FAILED', error=repr(e))
    save()
    raise
