"""Print-only London bottom mask attribution for the same existing Coin2024 b20 case."""
import datetime, hashlib, json, os, subprocess
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
R = P/'build/scratch/claude-orchard/current-recovery-20261216'
O = R/'coin-existing-2024-bottom-trials-07517454902c'
W = P/'.claude/worktrees/triple-native-spectacle-fix-20261216-codex'
OLD = P/'.claude/worktrees/triple-viewer-readiness-codex'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
raw = R/'final-regression-ordinary-idle-repair/raw-per-game-deltas.json'
row = next(x for x in json.loads(raw.read_text())['searched_slower']
           if x['key'] == 'coinflip_regression_d5_s2002' and x['gi'] == 22)
pg = R/'plan-owned-build-07517454902c-spectacle-main2-contract/pgo/receipt.json'
b = json.loads(pg.read_text())
assert b['source'] == '07517454902c77932a6e17e1bad31b72e413ded3'
current = Path(b['binaries']['mtg']['path'])
previous = P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/mtg'
assert sha(current) == b['binaries']['mtg']['sha256']
assert sha(previous) == 'ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e'
for name in ('deck', 'profile'):
    assert sha(W/row['job'][name]) == sha(OLD/row['job'][name])
assert not O.exists(), 'Preserve attempts; no automatic retry'
O.mkdir()
pins = {str(p): sha(p) for p in (Path(__file__), raw, pg, current, previous)}
r = dict(owner='/root/resume_continuity_backup/takeover_continuity_backup/continuity_standby/continuity_backup/replacement_standby',
         driver_pid=os.getpid(), started=now(), stage='PREPARED', new_cohort=False,
         original_key=row['key'], original_gi=22, seed=2024, budget_ms=20,
         concurrency_exception='One existing physical case, one engine at a time, one small-job slot with2GiB; separate print-only bottom-mask/root logs beside the one-worker standard Triple baseline.',
         adopted=False, pins=pins, arms=[])
def save():
    tmp=O/'receipt.tmp'; tmp.write_text(json.dumps(r, indent=2)+'\n'); tmp.replace(O/'receipt.json')
save()
for label, tree, image in (('old6b', OLD, previous), ('current075', W, current)):
    expected_source = '6b63bd916d387fd7efb42ac3a848d19021efab8b' if label == 'old6b' else b['source']
    assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=tree,text=True).strip() == expected_source
    assert not subprocess.check_output(['git','status','--porcelain','--','src'],cwd=tree,text=True).strip()
    for path in (tree/'src/cards/data/cards.json',tree/'src/ai/data/heuristic_defaults.env'):
        pins[str(path)] = sha(path)
    assert all(sha(Path(p)) == v for p, v in pins.items())
    arm = O/label; arm.mkdir()
    job = dict(row['job'])
    job.update(name='coinflip_regression_d5_s2002__gi22__'+label, games=1,
               seed=2024, game_index=22, budget_ms=20)
    job.pop('weight', None)
    for name in ('deck','profile'):
        job[name] = str(tree/job[name]); pins[job[name]] = sha(Path(job[name]))
    manifest = arm/'manifest.json'; manifest.write_text(json.dumps({'jobs':[job]}, indent=2)+'\n')
    pins[str(manifest)] = sha(manifest)
    env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_'))
           and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
    env['MTG_TRACE'] = 'search'
    env['MTG_FS_ROOT_DUMP'] = '1'
    env['MTG_BOTTOM_TRIAL_TRACE'] = '1'
    env['MTG_HEURISTIC_DEFAULTS_FILE'] = str(tree/'src/ai/data/heuristic_defaults.env')
    command = ['bash',str(P/'scripts/box_lane.sh'),'--slots','1','--cap-gb','2','--',
               str(image),'--batch',str(manifest),'--threads','1',
               '--game-log-dir',str(arm/'wins'),'--game-trace-dir',str(arm/'traces')]
    with (arm/'stdout').open('w') as out, (arm/'stderr').open('w') as err:
        c = subprocess.Popen(command,cwd=tree,env=env,stdout=out,stderr=err,start_new_session=True)
        start = Path(f'/proc/{c.pid}/stat').read_text().split(') ',1)[1].split()[19]
        item = dict(label=label, command=command, child_pid=c.pid, child_starttime=start, started=now())
        r['arms'].append(item);r['stage']='RUNNING_'+label;save();print(json.dumps(item),flush=True)
        item.update(returncode=c.wait(),finished=now());save()
    assert item['returncode'] == 0
    assert len(list((arm/'wins').glob('*.wins'))) == 1
    assert len(list((arm/'traces').glob('*.json'))) == 1
    assert all(sha(Path(p)) == v for p,v in pins.items())
r.update(stage='COMPLETE_REQUIRES_RESULT_REVIEW',finished=now());save()
print(json.dumps({k:v for k,v in r.items() if k!='pins'}),flush=True)
