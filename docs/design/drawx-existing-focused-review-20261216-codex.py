"""Existing changed-game traces and two current-source deep recoveries; no new cohort."""
import concurrent.futures, datetime, hashlib, json, os, subprocess, threading
from pathlib import Path
P = Path('/workspaces/MagicDeckTester')
R = P / 'build/scratch/claude-orchard/current-recovery-20261216'
O = R / 'drawx-existing-focused-review-47f5d05d7dcb'
quality = R / 'drawx-existing-smoke-coin-quality-47f5d05d7dcb'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
review_path = quality / 'terminal-reviewed.json'
review = json.loads(review_path.read_text())
assert review['result'] == 'ACTUAL_316_EXISTING_JOBS_PER_GAME_REVIEW'
assert not review['comparisons']['preserved40db']['searched_slower']
manifest_path = quality / 'manifest.json'
original = {j['name']: j for j in json.loads(manifest_path.read_text())['jobs']}
assert not O.exists(), 'Preserve attempts; no automatic retry'
O.mkdir()
pins = {str(p): sha(p) for p in (Path(__file__), review_path, manifest_path, quality / 'baseline-map.json')}
traces = [('coinflip_smoke_d0_s1001', 481), ('coinflip_smoke_d0_s1001', 654),
          ('alchemist_smoke_d5_s1001', 57), ('coinflip_regression_d3_s2002', 4)]
deep = [('coinflip_smoke_d5_s1001', 39), ('coinflip_regression_d5_s3003', 12)]
config = {
 'old075': (P / '.claude/worktrees/triple-native-spectacle-fix-20261216-codex',
            R / 'plan-owned-build-07517454902c-spectacle-main2-contract/pgo/receipt.json', 1),
 'current47': (P / '.claude/worktrees/coin-drawx-float-fix-20261216-codex',
               R / 'plan-owned-build-47f5d05d7dcb-drawx-float-fix-sole-2/pgo/receipt.json', 2)}
arms = {}
for label, (tree, build_path, slots) in config.items():
 build = json.loads(build_path.read_text())
 assert build['stage'] == 'COMPLETE_CURRENT_SOURCE_PGO' and build['returncode'] == 0
 assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=tree, text=True).strip() == build['source']
 assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=tree, text=True).strip()
 binary = Path(build['binaries']['mtg']['path'])
 assert sha(binary) == build['binaries']['mtg']['sha256'] and binary.resolve().is_relative_to(P / 'build')
 for path in (build_path, binary): pins[str(path)] = sha(path)
 out = O / label; out.mkdir()
 jobs = []
 for key, gi in traces + (deep if label == 'current47' else []):
  j = dict(original[key]); is_deep = (key, gi) in deep
  j.update(name=key + '__gi' + str(gi) + ('__deep8' if is_deep else '__trace'),
           seed=j['seed'] + gi - j.get('game_index', 0), game_index=gi, games=1, weight=1)
  if is_deep: j.update(depth=8, budget_ms=0, ignore_play_profile=True)
  for field in ('deck', 'profile'):
   path = tree / Path(j[field]).relative_to(config['current47'][0])
   assert path.is_file(); j[field] = str(path)
   for f in path.parent.iterdir():
    if f.is_file(): pins[str(f)] = sha(f)
  jobs.append(j)
 manifest = out / 'manifest.json'; manifest.write_text(json.dumps(dict(jobs=jobs), indent=2) + '\n')
 pins[str(manifest)] = sha(manifest)
 defaults = tree / 'src/ai/data/heuristic_defaults.env'; pins[str(defaults)] = sha(defaults)
 arms[label] = dict(tree=str(tree), source=build['source'], output=str(out), jobs=len(jobs), slots=slots,
    defaults=str(defaults), command=['bash', str(P / 'scripts/box_lane.sh'), '--slots', str(slots),
    '--cap-gb', '2', '--', str(binary), '--batch', str(manifest), '--threads', str(slots),
    '--game-log-dir', str(out / 'wins'), '--game-trace-dir', str(out / 'traces')])
r = dict(pid=os.getpid(), owner='continuity_backup/tenth_backup',
 backup='continuity_standby/fresh_continuity_coordinator/eleventh_backup', started=now(),
 stage='STARTING_EXISTING_FOCUSED_REVIEW', pins=pins, arms=arms, new_cohort=False, adopted=False,
 reason='Two immutable binaries require separate pools: four existing changed games each, plus ONLY the two remaining Coin slower games at d8/b0 in the current-source pool. Small lane admission serializes against the sole memory build; old1slot2GiB/current2slots4GiB. No42/807 rerun or comparator.')
lock = threading.Lock()
def save():
 with lock:
  tmp = O / 'receipt.tmp'; tmp.write_text(json.dumps(r, indent=2) + '\n'); tmp.replace(O / 'receipt.json')
save()
def run(item):
 label, a = item; out = Path(a['output'])
 env = {k:v for k,v in os.environ.items() if not k.startswith(('MTG_', 'PGO_', 'KM_', 'MULLGEN_', 'H_')) and k not in ('LD_PRELOAD', 'MALLOC_CONF', 'THREADS')}
 env.update(MTG_HEURISTIC_DEFAULTS_FILE=a['defaults'], MTG_TRACE='search')
 with (out / 'run.stdout').open('w') as stdout, (out / 'run.stderr').open('w') as stderr:
  child = subprocess.Popen(a['command'], cwd=a['tree'], env=env, stdin=subprocess.DEVNULL, stdout=stdout, stderr=stderr, start_new_session=True)
  stat = Path('/proc/' + str(child.pid) + '/stat').read_text()
  a.update(child_pid=child.pid, child_starttime=stat[stat.rfind(')') + 2:].split()[19], stage='RUNNING', started=now()); save()
  a['returncode'] = child.wait()
 a.update(stage='ACTUAL_TERMINAL_REQUIRES_REVIEW', finished=now()); save()
 assert a['returncode'] == 0, label
 assert '=== BATCH done (' + str(a['jobs']) + ' jobs,' in (out / 'run.stdout').read_text()
 assert len(list((out / 'wins').glob('*.wins'))) == a['jobs']
 print(json.dumps(dict(arm=label, returncode=a['returncode'], jobs=a['jobs'], finished=a['finished'])), flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
 list(pool.map(run, arms.items()))
assert all(sha(Path(p)) == v for p,v in pins.items())
r.update(stage='COMPLETE_REQUIRES_EACH_TRACE_AND_DEEP_RESULT_REVIEW', finished=now()); save()
print(json.dumps(dict(stage=r['stage'], path=str(O))), flush=True)
