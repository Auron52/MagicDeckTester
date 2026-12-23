"""Reverify obsolete official build receipts; never claim a missing tool exit."""
from pathlib import Path
import datetime, hashlib, json, re, subprocess

p=Path('/workspaces/MagicDeckTester')
r=p/'build/scratch/cantrips-analysis-20261222/convergence-reorder'
root=r/'small-hand-fixture-tree'
sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
pre=json.loads((r/'a162-pgo.pre-training-inputs.json').read_text())
q=json.loads((r/'a162-pgo.qualified.json').read_text())
assert (r/'a162-pgo.rc').read_text().strip()==(r/'a162-pgo.wrapper.rc').read_text().strip()=='0'
assert q['normal_rc']==0 and q['source_tree']==pre['source_tree'] and q['test_tree']==pre['test_tree']
for spec in (pre['pins'],q['pins']):
    for rel,h in spec.items(): assert sha(root/rel)==h,rel
for section,key in [('src','source_tree'),('test','test_tree')]:
    assert subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD:'+section],text=True).strip()==q[key]
assert not subprocess.check_output(['git','-C',str(root),'status','--porcelain','--untracked-files=no'],text=True).strip()
train=root/'build/pgo-work'
manifest=json.loads((train/'train.manifest.json').read_text())
assert manifest==json.loads((r/'a162-pgo.training-preview.json').read_text())
jobs=manifest['jobs']
assert len(jobs)==9 and all(j['games']==48 and j['seed']==7001 for j in jobs)
log=(train/'train.log').read_text()
assert '=== BATCH done (9 jobs, 432 games) ===' in log
rows=re.findall(r'^(.+?): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)',log,re.M)
assert len(rows)==9 and {x[0]for x in rows}=={j['name']for j in jobs} and all(int(x[1])==48 for x in rows)
cache=(train/'CMakeCache.txt').read_text()
assert 'CMAKE_BUILD_TYPE:STRING=Release' in cache and '-fprofile-use=' in cache and '-fprofile-partial-training' in cache and '-flto=1' in cache
assert (root/'build/PGO/SRC_TREE').read_text().strip()==(train/'TRAIN_SRC_TREE').read_text().strip()==q['source_tree']
receipt=dict(status='HISTORICAL_A162_OFFICIAL_PGO_BUILD_RECEIPT_REVERIFIED',
    utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
    source_tree=q['source_tree'],test_tree=q['test_tree'],
    official_build_child_normal_rc=q['normal_rc'],helper_rc_marker=0,wrapper_rc_marker=0,
    external_actual_tool_exit_available=False,
    external_exit_limitation='Original cell1288 settled without forwarded response; actual tool session1471 unavailable. No external launcher-exit0 synthesized. Official driver records actual subprocess build return0 and rechecks frozen inputs before qualified build receipt.',
    reverification_initial_attempt='Read-only check first used nonexistent build/PGO/CMakeCache.txt and exited1 FileNotFoundError. Corrected to actual build/pgo-work/CMakeCache.txt; no engine/build repeated.',
    training_jobs=9,training_games=432,
    training_summaries=[dict(name=a,played=int(b),average=float(c),digest=d,thread_wall_ms=int(e),units=int(f),cpu_ms=int(g))for a,b,c,d,e,f,g in rows],
    input_receipt_sha256=sha(r/'a162-pgo.pre-training-inputs.json'),
    qualified_receipt_sha256=sha(r/'a162-pgo.qualified.json'),
    qualifier_sha256=sha(Path(__file__)),
    scope='Obsolete sourcea162, not current4dd8. No functional/searchquality/adoption/cost certificate. Never restamp/reuse for current source. Release source/test freeze ONLY for this obsolete clone; PRIVATE4dd8 remains frozen.')
f=r/'a162-pgo.final-reverification.json'
assert not f.exists()
f.write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt,indent=2))
