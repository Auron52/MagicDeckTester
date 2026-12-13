"""isolation1042: does any A game depend on what ran before it on its thread? (2026-12-13, after the Weather memo-key leak)

The resource memo (and other thread_local caches) outlive games and jobs, so a key that misses an input makes a game's
result depend on the job mix and order (found: AA 1506053, 5ac... fixed in 5f8c1cac4). This re-runs cpupop1039's 34,500
fresh1017 trial jobs on ISO_BINARY (default S8/mtg-i135-keyfix) in a SHUFFLED order (fixed permutation seed), one
pooled batch through heavy_run, and compares every game's win turn, digest and units with cpupop1039's cand arm
(i134, forward order). i135 differs from i134 only in memo-key bytes on boards with a pay-per-life source and the ideal
order on (AccomplishedAlchemist), so every NON-AA game must be identical; any difference is an isolation defect.
AA is compared against ISO_AA_REF (a forward-order i135 run of the same AA jobs, made with ISO_AA_FORWARD=1 in the
small lane) when present.
Output S8/<ISO_NAME, default isolation1042>/meta.json.
"""
from pathlib import Path
import collections, datetime, hashlib, json, os, random, subprocess, sys
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
d = s8 / os.environ.get('ISO_NAME', 'isolation1042')
binary = Path(os.environ.get('ISO_BINARY', str(s8 / 'mtg-i135-keyfix')))
ref = s8 / 'cpupop1039'
workers = int(os.environ.get('ISO_WORKERS', '24'))
aa_forward = os.environ.get('ISO_AA_FORWARD') == '1'
env = dict(os.environ, MTG_RSS_CAP_GB='30', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
for k in list(env):
    if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
        env.pop(k)
for k in ['MTG_RESOURCE_BOARD_CHECK', 'MTG_TRACE', 'MTG_PGO', 'MTG_FD_ORACLE']:
    env.pop(k, None)
jobs = json.loads((ref / 'manifest.json').read_text())['jobs']
if aa_forward:
    out = d.parent / (d.name + '-aa-forward')
    out.mkdir(exist_ok=True)
    aa = [j for j in jobs if '__AccomplishedAlchemist_' in j['name']]
    (out / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=aa), indent=2) + '\n')
    with (out / 'batch.out').open('w') as o, (out / 'batch.err').open('w') as e:
        rc = subprocess.call(['bash', str(root / 'scripts/box_lane.sh'), '--slots', '2', '--cap-gb', '4', '--', str(binary),
                              '--batch', str(out / 'manifest.json'), '--threads', '2', '--game-log-dir', str(out / 'wins')],
                             env=env, stdout=o, stderr=e)
    print('aa forward rc', rc)
    sys.exit(rc)
if not (d / 'meta.json').exists():
    d.mkdir()
    shuffled = list(jobs)
    random.Random(1042).shuffle(shuffled)
    (d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=shuffled), indent=2) + '\n')
    meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), binary=str(binary),
                binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(), jobs=len(shuffled), workers=workers,
                rss_cap_gb=30, permutation_seed=1042, reference='cpupop1039 cand (i134, forward order)')
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (d / 'batch.out').open('w') as o, (d / 'batch.err').open('w') as e:
        rc = subprocess.call(['bash', str(root / 'scripts/heavy_run.sh'), str(binary), '--batch', str(d / 'manifest.json'),
                              '--threads', str(workers), '--game-log-dir', str(d / 'wins')], env=env, stdout=o, stderr=e)
    meta.update(engine_own_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'FAILED')
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    if rc != 0:
        sys.exit(rc)
meta = json.loads((d / 'meta.json').read_text())


def read(wdir):
    g = {}
    for j in jobs:
        w, u = wdir / (j['name'] + '.wins'), wdir / (j['name'] + '.units')
        if not w.exists():
            continue
        us = {a[0]: int(a[1]) for l in u.read_text().splitlines() if len(a := l.split()) == 2}
        deck = j['name'].split('__', 1)[1].rsplit('_fresh_c', 1)[0]
        for l in w.read_text().splitlines():
            a = l.split()
            if len(a) == 3:
                g[(deck, a[0])] = (int(a[1]), a[2], us[a[0]])
    return g


new, old = read(d / 'wins'), read(ref / 'wins-cand')
assert len(new) == len(old) == 34500, (len(new), len(old))
non_aa = [k for k in new if k[0] != 'AccomplishedAlchemist']
diff = [k for k in non_aa if new[k] != old[k]]
res = dict(non_aa_games=len(non_aa), non_aa_differing=len(diff), non_aa_diff=[list(k) + list(old[k]) + list(new[k]) for k in diff[:50]])
aa_ref = d.parent / (d.name + '-aa-forward') / 'wins'
if aa_ref.exists():
    fwd = read(aa_ref)
    aa = [k for k in new if k[0] == 'AccomplishedAlchemist']
    if len(fwd) == len(aa):
        dd = [k for k in aa if new[k] != fwd[k]]
        res.update(aa_games=len(aa), aa_differing_vs_forward=len(dd), aa_diff=[list(k) + list(fwd[k]) + list(new[k]) for k in dd[:50]])
    aa_i134 = [k for k in aa if new[k] != old[k]]
    res.update(aa_differing_vs_i134=len(aa_i134))
meta.update(status='COMPLETE', result=res, analysed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print(json.dumps({k: v for k, v in res.items() if not k.endswith('diff')}))
for row in res['non_aa_diff'][:20]:
    print(row)
