"""Diagnose existing flat Orchard fold on exactly the four original Coin slower games."""
import datetime, hashlib, json, os, subprocess, time
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-native-spectacle-fix-20261216-codex'
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
O = R / 'coin-existing-flatfold0-07517454902c'
source = '07517454902c77932a6e17e1bad31b72e413ded3'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=W, text=True).strip() == source
assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=W, text=True).strip()
raw = R / 'final-regression-ordinary-idle-repair/raw-per-game-deltas.json'
build = R / 'plan-owned-build-07517454902c-spectacle-main2-contract/pgo/receipt.json'
pg = json.loads(build.read_text())
assert pg['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and pg['returncode'] == 0 and pg['source'] == source
binary = Path(pg['binaries']['mtg']['path'])
assert sha(binary) == pg['binaries']['mtg']['sha256']
assert binary.resolve().is_relative_to(P / 'build')
rows = [x for x in json.loads(raw.read_text())['searched_slower'] if x['key'].startswith('coinflip')]
assert len(rows) == 4 and {(x['key'], x['gi']) for x in rows} == {
    ('coinflip_smoke_d5_s1001', 39), ('coinflip_regression_d5_s2002', 22),
    ('coinflip_regression_d5_s3003', 12), ('coinflip2hg_regression_d5_s2002', 22)}
assert not O.exists(), 'Preserve attempts; no automatic retry'
O.mkdir()
pins = {str(p): sha(p) for p in (raw, build, binary, Path(__file__))}
jobs = []
for row in rows:
    for factor in (1,):
        job = dict(row['job'])
        gi = row['gi']
        job.update(name=row['key'] + '__gi' + str(gi) + '__flatfold0_b' + str(20 * factor),
                   games=1, seed=job['seed'] + gi - job.get('game_index', 0),
                   game_index=gi, budget_ms=20 * factor, weight=1)
        for name in ('deck', 'profile'):
            path = W / job[name]
            pins[str(path)] = sha(path)
            job[name] = str(path)
        jobs.append(job)
manifest = O / 'manifest.json'
manifest.write_text(json.dumps({'jobs': jobs}, indent=2) + '\n')
pins[str(manifest)] = sha(manifest)
env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env.update(MTG_HEURISTIC_DEFAULTS_FILE=str(W / 'src/ai/data/heuristic_defaults.env'), MTG_TRACE='search', MTG_GREEDY_ORCHARD_FLAT_FOLD='0')
pins[env['MTG_HEURISTIC_DEFAULTS_FILE']] = sha(Path(env['MTG_HEURISTIC_DEFAULTS_FILE']))
command = ['bash', str(P / 'scripts/box_lane.sh'), '--slots', '2', '--cap-gb', '2', '--',
           str(binary), '--batch', str(manifest), '--threads', '2',
           '--game-log-dir', str(O / 'wins'), '--game-trace-dir', str(O / 'traces')]
receipt = dict(owner='/root/resume_continuity_backup/takeover_continuity_backup/continuity_standby/continuity_backup/fresh_standby',
               pid=os.getpid(), source=source, stage='STARTING', started=now(), pins=pins,
               command=command, original_cases=rows, jobs=4, new_cohort=False, adopted=False, diagnostic_flag={"MTG_GREEDY_ORCHARD_FLAT_FOLD":"0"},
               concurrency_exception='Two-slot small-job lane beside preserved one-worker Triple baseline; fourGiB cap. Same four original cases, b20, existing flag only; no source/profile/budget adoption.')
def save():
    p = O / 'receipt.tmp'; p.write_text(json.dumps(receipt, indent=2) + '\n'); p.replace(O / 'receipt.json')
save()
with (O / 'run.stdout').open('w') as out, (O / 'run.stderr').open('w') as err:
    child = subprocess.Popen(command, cwd=W, env=env, stdout=out, stderr=err, start_new_session=True)
    start = Path(f'/proc/{child.pid}/stat').read_text().split(') ', 1)[1].split()[19]
    receipt.update(stage='RUNNING', child_pid=child.pid, child_starttime=start);save()
    print(json.dumps({k:v for k,v in receipt.items() if k not in ("pins","original_cases")}), flush=True)
    rc = child.wait()
receipt.update(stage='TERMINAL_REQUIRES_REVIEW', returncode=rc, finished=now());save()
assert rc == 0
assert all(sha(Path(path)) == digest for path,digest in pins.items())
assert '=== BATCH done (4 jobs,' in (O / 'run.stdout').read_text()
assert len(list((O / 'wins').glob('*.wins'))) == 4
receipt.update(stage='COMPLETE_REQUIRES_RESULT_REVIEW');save()
print(json.dumps({k:v for k,v in receipt.items() if k not in ('pins','original_cases')}), flush=True)
