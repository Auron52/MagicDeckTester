"""Explicit alone-box Donate fallback phases; default invocation launches nothing.

Root must review each completed phase before launching the next. The user permits
this fallback when the main readiness work is exhausted or genuinely stuck.
"""
import argparse
import atexit
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import time

P = Path('/workspaces/MagicDeckTester')
R = P/'.claude/worktrees/donate-mulligan-20261215-codex'
O = P/'logs/Donate_mullgen/fallback-20261215'
B = P/'build/offmount/logs/Donate_mullgen/fallback-20261215'
PREP = P/'logs/Donate_mullgen/postcompact-preparation-20261215/receipt.json'
HELPER = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
TREES = {'src':'82fe9c4cabdb79991b4363ecc66f38fd036751fb',
         'test':'b1d427ac9b5a50d8934e7f5fdfe1d1e3920c482c',
         'scripts':'e81fa0ae60d0a9cda844a066274e028cf65f7bb7'}
GIB = 1024**3
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('phase', choices=['settings','scout','generate'])
parser.add_argument('--launch', action='store_true')
args = parser.parse_args()
if not args.launch:
    print('PREPARED_NOT_LAUNCHED: explicit phase, alone box, reviewed predecessor required')
    raise SystemExit(0)
sha = lambda p: hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *a: subprocess.check_output(['git',*a],cwd=R,text=True).strip()
prep = json.loads(PREP.read_text())
assert prep['stage']=='PREPARED_NOT_LAUNCHED'
assert prep['trees']=={**TREES,'scripts':'1608a9fd89e4c72312e2522eff78d6dd21c4495d'}
# This later script-only change routes A/B scratch beneath the staged output
# root. The official PGO provenance remains the actual original build receipt.
assert subprocess.check_output(['git','diff','3e8e42649af1838f43d865298a0c829165ad3552',
                                'HEAD','--name-only','--','scripts'],cwd=R,text=True).splitlines()==['scripts/mullgen.sh']
assert sha(HELPER)=='5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('donate_guard',HELPER)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
deck = R/'decks/Donate/Donate.cod'
profile = deck.with_suffix('.profile.json')
value = deck.with_suffix('.value.json')
binaries = {n:R/'build/PGO'/n for n in ('mtg','mtg-analyze')}
assert sha(deck)==prep['baseline_deck_sha256']
assert all(sha(p)==prep['installed_binaries'][n] for n,p in binaries.items())
assert not value.exists()
before = json.loads(profile.read_text())
if args.phase=='settings':
    assert sha(profile)==prep['baseline_profile_sha256']
    assert sorted(p.name for p in deck.parent.iterdir())==['Donate.cod','Donate.profile.json']
else:
    vp=before.get('value_play',{})
    assert all(type(vp.get(k)) is int and vp[k]>0 for k in
               ('mull_gen_depth','mull_gen_budget_ms','expected_buckets'))
    prior = O/('settings' if args.phase=='scout' else 'scout')/'receipt.json'
    predecessor = json.loads(prior.read_text())
    assert predecessor['stage']=='COMPLETE_'+('SETTINGS' if args.phase=='scout' else 'SCOUT')
    reviewed=prior.with_name('terminal-reviewed.json')
    verdict=json.loads(reviewed.read_text())
    assert verdict['proceed_to']==args.phase and verdict['review_passed'] is True
    assert verdict['receipt_sha256']==sha(prior)
    assert verdict['phase_log_sha256']==sha(prior.with_name('phase.log'))
    assert sha(profile)==predecessor['profile_after_sha256']
    assert predecessor['deck_sibling_hashes']=={p.name:sha(p) for p in deck.parent.iterdir() if p.is_file()}
paths = [Path(__file__),PREP,HELPER,deck,R/'src/cards/data/cards.json',
         Path(prep['defaults_file']),*binaries.values()]
if args.phase!='settings': paths.append(profile)
pins = {str(p):sha(p) for p in paths}
if args.phase!='settings':
    assert all(sha(Path(p))==digest for p,digest in predecessor['pins'].items())
    pins={**predecessor['pins'],**pins,str(prior):sha(prior),str(reviewed):sha(reviewed)}
def frozen():
    assert {k:git('rev-parse','HEAD:'+k) for k in TREES}==TREES
    assert not git('status','--porcelain','--','src','test','scripts','references')
    assert all(sha(Path(p))==digest for p,digest in pins.items())
    assert (R/'build/PGO/SRC_TREE').read_text().strip()==TREES['src']
    assert not value.exists()
def mem():
    return {a.rstrip(':'):int(b)*1024 for a,b,*_ in
            (l.split() for l in Path('/proc/meminfo').read_text().splitlines())}
def foreign(sid=None):
    found=[]
    for p in Path('/proc').iterdir():
        if not p.name.isdigit(): continue
        try:
            s=(p/'stat').read_text().split(') ',1)[1].split()
            comm=(p/'comm').read_text().strip()
            if s[0]!='Z' and int(s[3])!=sid and (comm.startswith('mtg') or comm in ('cc1plus','lto1','lto-wrapper','ninja')):
                found.append({'pid':int(p.name),'starttime':s[19],'comm':comm})
        except (FileNotFoundError,ProcessLookupError): pass
    return found
frozen()
if not O.exists():
    assert not B.exists(); B.mkdir(parents=True)
    O.symlink_to(B,target_is_directory=True)
assert O.resolve()==B.resolve()
out=O/args.phase
out.mkdir() # immutable attempt; never overwrite a prior phase
shutil.copy2(profile,out/'baseline-profile.before.json')
record={'owner':'/root','backup':'/root/postcompact_continuity_backup',
        'pid':os.getpid(),'started':now(),'phase':args.phase,'trees':TREES,'pins':pins,
        'driver_starttime':Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
        'boot_id':Path('/proc/sys/kernel/random/boot_id').read_text().strip(),
        'stage':'WAITING_ALONE','peak_committed_bytes':0,'cap_bytes':14*GIB,
        'recipe':'canonical fast; no settings/sample/seed overrides',
        'continuation':'owner reviews predecessor and explicitly launches next phase; no automatic generation'}
def save():
    tmp=out/'receipt.json.tmp'; tmp.write_text(json.dumps(record,indent=2)+'\n'); tmp.replace(out/'receipt.json')
child=None; start=None; done=False
def cleanup():
    if done: return
    if child is not None and start is not None:
        record['cleanup_signalled']=guard.signal_owned_session(child.pid,start,signal.SIGKILL)
    record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now()); save()
atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f: (_ for _ in ()).throw(SystemExit(128+s)))
save(); print(json.dumps({'READY':True,'pid':os.getpid(),'phase':args.phase}),flush=True)
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    frozen(); m=mem()
    assert not foreign(), 'An alone-box phase must not overlap the main run or a compiler'
    assert m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB
    assert shutil.disk_usage(P).free>=6*GIB and shutil.disk_usage(B).free>=6*GIB
    canonical=R/'logs/Donate_mullgen'
    if args.phase=='generate':
        assert not canonical.exists() and not canonical.is_symlink()
        (O/'canonical').mkdir(); canonical.parent.mkdir(exist_ok=True)
        canonical.symlink_to(O/'canonical',target_is_directory=True)
        testlogs=R/'test/logs'
        assert not testlogs.exists() and not testlogs.is_symlink()
        (O/'test-logs').mkdir(); testlogs.symlink_to(O/'test-logs',target_is_directory=True)
    commands={'settings':['python3','scripts/mullgen_finalize.py','decks/Donate/Donate.cod','--write'],
              'scout':[str(binaries['mtg-analyze']),'decks/Donate/Donate.cod','--cards-json','src/cards/data/cards.json','--gen-mulligan','recommend'],
              'generate':['bash','scripts/mullgen.sh','run','decks/Donate','fast']}
    env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_'))
         and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS','REGRESSION_GT','REGRESSION_GT_LOGS')}
    env.update(MTG_RSS_CAP_GB='14',MTG_PGO_REQUIRE='1',MTG_BUILD_JOBS='1',
               MTG_BIN=str(binaries['mtg']),MTG_ANALYZE_BIN=str(binaries['mtg-analyze']),
               MTG_HEURISTIC_DEFAULTS_FILE=prep['defaults_file'])
    record.update(stage='RUNNING_'+args.phase.upper(),command=commands[args.phase],
                  actual_nproc=int(subprocess.check_output(['nproc'],text=True)),
                  environment={k:v for k,v in env.items() if k.startswith('MTG_')})
    with (out/'phase.log').open('w') as log:
        child=subprocess.Popen(commands[args.phase],cwd=R,env=env,stdout=log,stderr=subprocess.STDOUT,start_new_session=True)
        start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
        record.update(child_pid=child.pid,child_starttime=start); save()
        print(json.dumps({'CHILD_READY':True,'pid':child.pid,'starttime':start}),flush=True)
        while child.poll() is None:
            members=guard.session_members(child.pid); used=sum(p['rss_bytes']+p['swap_bytes'] for p in members)
            m=mem(); other=foreign(child.pid)
            record.update(last_observed=now(),committed_bytes=used,
                          host_available_bytes=m['MemAvailable'],host_swap_free_bytes=m['SwapFree'],
                          host_disk_free_bytes=shutil.disk_usage(P).free,build_disk_free_bytes=shutil.disk_usage(B).free)
            record['peak_committed_bytes']=max(record['peak_committed_bytes'],used)
            if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or min(record['host_disk_free_bytes'],record['build_disk_free_bytes'])<4*GIB or other:
                record.update(stage='GUARD_STOP_PRESERVE',guard_fired=now(),foreign_work=other); save()
                guard.signal_owned_session(child.pid,start,signal.SIGKILL); child.wait()
                raise RuntimeError('Resource or alone-box guard; preserve all artifacts and review')
            save(); time.sleep(.5)
        record.update(returncode=child.wait(),finished=now()); save()
    assert record['returncode']==0 and not guard.session_members(child.pid)
    frozen()
    after=json.loads(profile.read_text())
    if args.phase=='settings':
        allowed={'mull_gen_depth','mull_gen_budget_ms','expected_buckets'}
        def without_contract(d):
            d=json.loads(json.dumps(d)); vp=d.pop('value_play',{})
            vp={k:v for k,v in vp.items() if k not in allowed}
            if vp: d['value_play']=vp
            return d
        assert without_contract(before)==without_contract(after)
        assert all(type(after['value_play'].get(k)) is int and after['value_play'][k]>0 for k in allowed)
        record['measured_contract']={k:after['value_play'][k] for k in sorted(allowed)}
    record.update(profile_after_sha256=sha(profile),
                  deck_sibling_hashes={p.name:sha(p) for p in deck.parent.iterdir() if p.is_file()},
                  stage='CANONICAL_GENERATE_RETURNED_ZERO_REQUIRES_EVIDENCE_REVIEW' if args.phase=='generate' else 'COMPLETE_'+args.phase.upper())
    done=True; save(); print(json.dumps({k:v for k,v in record.items() if k!='pins'}),flush=True)
