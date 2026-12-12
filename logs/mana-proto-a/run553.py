from pathlib import Path
import datetime, hashlib, json, os, subprocess

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
out = s8.parent/'inplay/whole553-refresh69-i79'
binary = s8/'mtg-i79-pgo'
expected = '5936c66c0ddf730b11edd2a910ecb000d9b617eb'
os.chdir(root)
assert json.loads((s8/'parity551.json').read_text())['status'] == 'COMPLETE'
assert json.loads((s8/'conv552/result.json').read_text())['all_jobs_complete']
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip() == expected
assert (root/'build/PGO/SRC_TREE').read_text().strip() == expected
assert not subprocess.check_output(['git','status','--porcelain','--untracked-files=no','--','src'],text=True).strip()
assert not (out/'batch.out').exists(), 'Never overwrite an existing measurement'
scope = json.loads((out/'scope.json').read_text())
scope['binary_sha256'] = json.loads((s8/'parity551.json').read_text())['sha256']
assert hashlib.sha256(binary.read_bytes()).hexdigest() == scope['binary_sha256']
for pair in scope['artifacts']:
    for artifact in pair.values():
        assert hashlib.sha256((root/artifact['path']).read_bytes()).hexdigest() == artifact['sha256']
jobs = json.loads((out/'manifest.run.json').read_text())['jobs']
assert len(jobs) == 142 and sum(j['games'] for j in jobs) == 142000
assert len(os.sched_getaffinity(0)) >= 16
scope.update(status='RUNNING',workers=16,binary=str(binary),started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(out/'scope.json').write_text(json.dumps(scope,indent=2)+'\n')
env = dict(os.environ, MTG_PGO='0', MTG_RSS_CAP_GB='28', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
with (out/'batch.out').open('w') as stdout, (out/'batch.err').open('w') as stderr:
    rc = subprocess.run([str(binary),'--batch',str(out/'manifest.run.json'),'--threads','16','--game-log-dir',str(out/'wins')],env=env,stdout=stdout,stderr=stderr).returncode
scope.update(status='ENGINE_FINISHED_UNANALYZED' if rc == 0 else 'INCOMPLETE',engine_exit=rc,finished_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(out/'scope.json').write_text(json.dumps(scope,indent=2)+'\n')
(out/'DONE').write_text('rc=%d\n'%rc)
print('whole553 engine exit',rc,flush=True)
raise SystemExit(rc if rc >= 0 else 128-rc)
