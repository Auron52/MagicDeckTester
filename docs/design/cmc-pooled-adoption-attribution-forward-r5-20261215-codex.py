"""Run the canonical attribution tool over pooled three-tier CMC/2HG cases.

The unmodified canonical tool handles replay and verdicts. Only scheduling,
volume placement, frozen inputs and own-session resource guards live here.
No GT/artifact mutation and no retry. Launch after table-ON terminal review.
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
import tarfile

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--launch', action='store_true')
a = ap.parse_args()
if not a.launch:
    print('PREPARED_NOT_LAUNCHED: requires actual reviewed table-ON terminal')
    raise SystemExit(0)
ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-viewer-controls-codex')
BASE = ROOT / 'logs/CMC_Burn_mullgen/r5-adoption-preparation-20261214'
OLD = BASE / 'table-attribution'
OUT = BASE / 'table-attribution-forward'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/cmc-adoption-attribution-r5-20261215')
HELPER = Path('/workspaces/MagicDeckTester/build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py')
BIN = ROOT / 'build/PGO/mtg'
GIB = 1024**3
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
git = lambda *args: subprocess.check_output(['git', *args], cwd=ROOT, text=True).strip()
assert not OUT.exists() and SCRATCH.is_dir() and not (SCRATCH/'cmcburn2hg').exists(), 'Immutable forward attempt'
prior=json.loads((OLD/'receipt.json').read_text())
assert prior['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY'
retirement=json.loads((OLD/'intentional-transport-retirement.json').read_text())
assert retirement['engine_interrupted'] is False and retirement['deleted_files'] is False
solo_report=(SCRATCH/'cmcburn.log').read_text()
assert 'baselines reproduced on both sides: True' in solo_report and 'unexplained: 0' in solo_report
assert sha(BIN) == 'bdcd708a26b406decc2b56d05bb268a9baf969fcb6a0add9a059de582668ef06'
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('cmc_attr_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
terminal_path = BASE / 'table-on/receipt.json'
terminal = json.loads(terminal_path.read_text())
assert terminal['stage'] == 'CANONICAL_TIERS_TERMINATED_REQUIRES_COMPLETE_EVIDENCE_REVIEW'
assert terminal['returncode'] in (0,1) and not terminal.get('guard_fired')
review_path = BASE / 'table-on/terminal-reviewed.json'
review = json.loads(review_path.read_text())
assert review['all_25_cases_14325_games_complete'] and review['fingerprints_and_gates_reviewed']
assert review['receipt_sha256'] == sha(terminal_path)
OUT.mkdir()
SCRATCH.mkdir(exist_ok=True)
run = OUT / 'pooled-run'
(run / 'wins').mkdir(parents=True)
(run / 'mtg.run').symlink_to(BIN)
jobs = []
paths = [Path(__file__), HELPER, BIN, terminal_path, review_path,
         BASE / 'expanded-baseline-reviewed.json', ROOT / 'test/keep_adoption_attribution.py',
         OLD/'receipt.json', OLD/'intentional-transport-retirement.json', SCRATCH/'cmcburn.log']
for tier in ('smoke','regression','overnight'):
    evidence = BASE / 'table-on/tier-evidence' / tier
    jobs.extend(json.loads((evidence/'manifest.json').read_text())['jobs'])
    for p in (evidence/'wins').glob('*.wins'):
        (run/'wins'/p.name).symlink_to(p)
        paths.extend([p, ROOT/'test/gt_logs'/p.name])
assert len(jobs) == len({j['name'] for j in jobs}) == 25
assert sum(j['games'] for j in jobs) == 14325
(run/'manifest.json').write_text(json.dumps({'jobs':jobs},indent=2)+'\n')
paths.extend([run/'manifest.json', *[p for p in (ROOT/'decks/CMC Burn').iterdir() if p.is_file()]])
pins = {str(p):sha(p) for p in paths}

def frozen():
    assert {k:git('rev-parse','HEAD:'+k) for k in ('src','test','scripts')} == {
        'src':'c9aec00fb0c0af967049a904d9ab6256edc08f6b',
        'test':'7bcb318abd430688569c2bf2d46732fddfcbf98b',
        'scripts':'cc85d3c2546dd9365c53839b43aa6c0834a24f52'}
    assert not git('status','--porcelain','--','src','test','scripts')
    assert all(sha(Path(p)) == h for p,h in pins.items())

def memory():
    return {a.rstrip(':'):int(b)*1024 for a,b,*_ in
            (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}

def foreign(sid=None):
    for p in Path('/proc').iterdir():
        if not p.name.isdigit(): continue
        try:
            s=(p/'stat').read_text().split(') ',1)[1].split()
            comm=(p/'comm').read_text().strip()
            if s[0]!='Z' and int(s[3])!=sid and (comm.startswith('mtg') or comm in ('cc1plus','lto1','lto-wrapper','ninja')): return True
        except (FileNotFoundError,ProcessLookupError): pass
    return False

record={'owner':'/root','pid':os.getpid(),'started':now(),'stage':'PREPARED',
        'pins':pins,'adoption':False,'ground_truth_accepted':False,'peak_committed_bytes':0,
        'completed_solo_reused_without_replay':True,
        'decks':{'cmcburn':{'returncode':0,'baselines_reproduced':True,'report_sha256':sha(SCRATCH/'cmcburn.log')}}}
save=lambda:(OUT/'receipt.json').write_text(json.dumps(record,indent=2)+'\n')
child,start,done=None,None,False

def cleanup():
    if not done and child is not None and start is not None:
        guard.signal_owned_session(child.pid,start,signal.SIGKILL)
    if not done:
        record.update(stage='FAILED_PRESERVED_NO_AUTO_RETRY',failed=now()); save()

atexit.register(cleanup)
signal.signal(signal.SIGTERM,lambda s,f:exit(128+s))
frozen();save()
print(json.dumps({'READY':True,'pid':os.getpid()}),flush=True)
def preserve(deck):
    source=SCRATCH/deck
    archive=SCRATCH/f'{deck}-complete.tar.gz'
    assert not archive.exists()
    record.update(stage='ARCHIVING_COMPLETE_TRACES',deck=deck);save()
    # Build-volume traversal and one host transfer avoid tens of thousands of
    # host-drive metadata RPCs. Every original trace remains present in scratch.
    with tarfile.open(archive,'w:gz',compresslevel=1) as tar:
        tar.add(source,arcname=deck)
    catalog={str(p.relative_to(source)):sha(p) for p in source.rglob('*') if p.is_file()}
    assert shutil.disk_usage(ROOT).free-archive.stat().st_size >= 4*GIB
    shutil.copyfile(archive,OUT/archive.name)
    assert sha(archive)==sha(OUT/archive.name)
    (OUT/f'{deck}-files-sha256.json').write_text(json.dumps(catalog,indent=2)+'\n')
    for suffix in ('log','err'):
        shutil.copyfile(SCRATCH/f'{deck}.{suffix}',OUT/f'{deck}.{suffix}')
    record.setdefault('archives',{})[deck]={'file':archive.name,'sha256':sha(archive),'files':len(catalog),'complete_source_path':str(source)}
    record.update(stage='DECK_REPLAY_PRESERVED_REQUIRES_ALL_GAME_REVIEW');save()

with Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    m=memory()
    assert not foreign() and m['MemAvailable']>=18*GIB and m['SwapFree']>=10*GIB
    assert shutil.disk_usage(ROOT).free>=6*GIB
    preserve('cmcburn')
    for key in ('cmcburn2hg',):
        frozen()
        destination=SCRATCH/key
        env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
        env['MTG_RSS_CAP_GB']='14'
        command=['python3','test/keep_adoption_attribution.py','combined',key,'--run-dir',str(run),'--out',str(destination)]
        with (SCRATCH/f'{key}.log').open('w') as out, (SCRATCH/f'{key}.err').open('w') as err:
            child=subprocess.Popen(command,cwd=ROOT,env=env,stdout=out,stderr=err,start_new_session=True)
            start=Path(f'/proc/{child.pid}/stat').read_text().split(') ',1)[1].split()[19]
            record.update(stage='RUNNING',deck=key,child_pid=child.pid,child_starttime=start,
                          command=command,environment={'MTG_RSS_CAP_GB':'14'},actual_nproc=int(subprocess.check_output(['nproc'],text=True)))
            save();print(json.dumps({'CHILD_READY':True,'deck':key,'pid':child.pid,'starttime':start}),flush=True)
            while child.poll() is None:
                members,m=guard.session_members(child.pid),memory()
                used=sum(x['rss_bytes']+x['swap_bytes'] for x in members)
                record.update(last_observed=now(),committed_bytes=used,host_available_bytes=m['MemAvailable'],host_disk_free_bytes=shutil.disk_usage(ROOT).free)
                record['peak_committed_bytes']=max(record['peak_committed_bytes'],used)
                if used>14*GIB or m['MemAvailable']<4*GIB or m['SwapFree']<10*GIB or shutil.disk_usage(ROOT).free<4*GIB or foreign(child.pid):
                    record.update(stage='GUARD_STOP_PRESERVE',guard_fired=now());save()
                    guard.signal_owned_session(child.pid,start,signal.SIGKILL);child.wait()
                    raise RuntimeError('Preserve this attempt; no automatic retry')
                save();time.sleep(.5)
            rc=child.wait()
        assert not guard.session_members(child.pid)
        assert rc in (0,1), 'Unexpected tool exit'
        report=(SCRATCH/f'{key}.log').read_text()
        assert 'baselines reproduced on both sides: True' in report, 'Exact OFF/ON reproduction failed'
        record.setdefault('decks',{})[key]={'returncode':rc,'baselines_reproduced':True,'report_sha256':sha(SCRATCH/f'{key}.log')}
        preserve(key)
        record.update(stage='DECK_REPLAY_PRESERVED_REQUIRES_ALL_GAME_REVIEW');save()
    frozen()
    record.update(stage='CANONICAL_ATTRIBUTION_REPLAYS_COMPLETE_REQUIRES_RESIDUE_REVIEW',finished=now())
    done=True;save()
    inventory={str(p.relative_to(OUT)):sha(p) for p in OUT.rglob('*') if p.is_file()}
    (OUT/'evidence-sha256.json').write_text(json.dumps(inventory,indent=2)+'\n')
    print(json.dumps({k:v for k,v in record.items() if k!='pins'}),flush=True)
