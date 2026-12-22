"""Fresh-build functional qualification only; never measures/adopts a policy."""
import datetime,fcntl,hashlib,json,os,re,shutil,subprocess,sys
from pathlib import Path
o=Path(__file__).resolve().parent
p=Path('/workspaces/MagicDeckTester')
mode=sys.argv[1]
assert mode in ('private','copy')
tag='spawn-mm-positive-v1' if mode=='private' else 'priority-copy-v1'
root=p/'.claude/worktrees/cantrips-convergence-20261222-codex' if mode=='private' else o/'lethal-response-fixture-tree'
st=json.loads((o/(tag+'-build.STAGED.json' if mode=='private' else tag+'.STAGED.json')).read_text())
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
git=lambda *a:subprocess.check_output(['git','-C',str(root),*a],text=True).strip()
assert (o/(tag+'-build.wrapper.rc')).read_text().strip()=='0'
for key,part in [('head','HEAD'),('source_tree','HEAD:src'),('test_tree','HEAD:test')]:assert git('rev-parse',part)==st[key]
assert not git('status','--porcelain','--untracked-files=no')
for rel,h in st.get('runtime_pins',st.get('source_pins',{})).items():assert sha(root/rel)==h,rel
lock=(o/(tag+'-functional.lock')).open('a');fcntl.flock(lock,fcntl.LOCK_EX)
dest=o/(tag+'-functional-binaries')
prior=o/('verification-'+tag+'.json')
if prior.exists():
    q=json.loads(prior.read_text())
    assert q['source_tree']==st['source_tree'] and q['test_tree']==st['test_tree'] and q['head']==st['head']
    for target,h in q['binary_pins'].items():assert sha(dest/target)==h,target
    # A second dependent observer reuses completed exact evidence, never repeats
    # a test run or overwrites an unexpected/partial result.
    if q['status']=='FRESH_FUNCTIONAL_QUALIFICATION_PASS' and q['all_checks_passed']:
        print('REUSED_EXACT_COMPLETED_QUALIFICATION',tag,sha(prior),flush=True)
        raise SystemExit(0)
    raise SystemExit('Existing qualification is incomplete or negative; preserve it for ROOT diagnosis.')
assert not dest.exists();dest.mkdir()
targets=['mtg','mtg-regression-test','mtg-cantrips-test']+(['mtg-analyze','mtg-test'] if mode=='private' else [])
for t in targets:shutil.copy2(root/'build/Release'/t,dest/t)
base={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','DOCTEST_'))}
base.update(MTG_RSS_CAP_GB='3',MTG_HEURISTIC_DEFAULTS_FILE=str(root/'src/ai/data/heuristic_defaults.env'))
flags=('MTG_CANTRIPS_BUCKETS','MTG_CANTRIPS_CANTRIP_PRUNE','MTG_CANTRIPS_SCRY_PRUNE','MTG_CANTRIPS_REORDER_PRUNE')
off={f:'0' for f in flags};on={f:'1' for f in flags}
receipt={'status':'RUNNING','mode':mode,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_tree':st['source_tree'],'test_tree':st['test_tree'],'head':st['head'],'all_checks_passed':False,'full_convergence':False,'binary_pins':{t:sha(dest/t)for t in targets},'checks':[],'qualification_driver_sha256':sha(Path(__file__))}
def save():(o/('verification-'+tag+'.json')).write_text(json.dumps(receipt,indent=2)+'\n')
save()
surface='Cantrips buckets menus:*,Cantrips repair:*,Cantrips scry experiment:*,Cantrips reorder experiment:*,Cantrips reorder followup:*,Cantrips response safety:*'
if mode=='private':
    checks=[('spawn-repair','mtg-cantrips-test','Cantrips buckets: paid Sleight retains next-turn Manamorphose only after current mana is exhausted,Cantrips buckets: future Manamorphose respects native hybrid funding and current fuel,Cantrips buckets: passive spawn allowance rejects changed objects and survives definition cache warming',{},3),('reg-default','mtg-regression-test',None,{},987),('ring','mtg-cantrips-test','Ring combat: the fresh loot hand replans an admitted second-main tail in both hosts',{},1),('cantrips-default','mtg-cantrips-test',None,{},84),('cantrips-all-four','mtg-cantrips-test',None,on,84),('full-baseline','mtg-test',None,off,5484),('full-default','mtg-test',None,{},5484),('full-all-four','mtg-test',None,on,5484),('human-restoration','mtg-cantrips-test',surface,{'MTG_HUMAN_PLAY':'1'},21),('unpruned-restoration','mtg-cantrips-test',surface,{'MTG_UNPRUNED':'1'},21)]
else:
    copied='Cantrips priority copies:*,Cantrips copy heuristic:*'
    allon=dict(on,MTG_CANTRIPS_MAIN1_PRUNE='1',MTG_CANTRIPS_LETHAL_RESPONSE_PRUNE='1',MTG_CANTRIPS_PRIORITY_COPY_PRUNE='1')
    checks=[('new-fixtures','mtg-cantrips-test',copied,{},8),('reg-default','mtg-regression-test',None,{},987),('reg-copy-on','mtg-regression-test',None,{'MTG_CANTRIPS_PRIORITY_COPY_PRUNE':'1'},987),('cantrips-baseline','mtg-cantrips-test',None,dict(off,MTG_CANTRIPS_MAIN1_PRUNE='0',MTG_CANTRIPS_LETHAL_RESPONSE_PRUNE='0',MTG_CANTRIPS_PRIORITY_COPY_PRUNE='0'),98),('cantrips-default','mtg-cantrips-test',None,{},98),('cantrips-all-seven','mtg-cantrips-test',None,allon,98),('human-restoration','mtg-cantrips-test',copied,{'MTG_HUMAN_PLAY':'1','MTG_CANTRIPS_PRIORITY_COPY_PRUNE':'1'},8),('unpruned-restoration','mtg-cantrips-test',copied,{'MTG_UNPRUNED':'1','MTG_CANTRIPS_PRIORITY_COPY_PRUNE':'1'},8)]
for name,target,case,env,count in checks:
    log=o/(tag+'-'+name+'.log');argv=[str(dest/target),'--no-colors=true']+(['--test-case='+case] if case else [])
    with log.open('w')as f:rc=subprocess.run(argv,cwd=root,env=dict(base,**env),stdout=f,stderr=subprocess.STDOUT).returncode
    text=log.read_text();counts={}
    for label in ('test cases','assertions'):
        m=re.search(r'\[doctest\] '+label+r':\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed',text)
        if m:counts[label]=dict(zip(('total','passed','failed'),map(int,m.groups())))
    ok=rc==0 and len(counts)==2 and counts['test cases']['total']==count and counts['test cases']['failed']==counts['assertions']['failed']==0
    row={'name':name,'target':target,'case':case,'env':env,'normal_rc':rc,'counts':counts,'expected_result_observed':ok,'log_sha256':sha(log)}
    receipt['checks'].append(row);save();print(json.dumps(row),flush=True)
    if not ok:receipt['status']='UNEXPECTED_RESULT';save();raise SystemExit(1)
receipt.update(status='FRESH_FUNCTIONAL_QUALIFICATION_PASS',all_checks_passed=True,scope='Exact freshly built fullcore and listed unit/restore cases only. Historical Ring negative preserved elsewhere; this executes paid native replacement. No PGO/per-game quality/performance/final-profile/viewer/adoption/full-convergence certificate.')
save()
