"""Run canonical native discovery alone, preserving evidence before any K edit."""
import datetime
import fcntl
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/donate-k18-20261216-codex'
O = P / 'build/scratch/claude-orchard/current-recovery-20261216/donate-k18-discovery-20261217'
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
binary = W / 'build/PGO/mtg-analyze'
deck = W / 'decks/Donate/Donate.cod'
profile = deck.with_suffix('.profile.json')
policy = deck.with_suffix('.buckets.json')
cards = W / 'src/cards/data/cards.json'

if '--worker' in sys.argv:
    sys.path.insert(0, str(W / 'scripts'))
    from mullgen_finalize import discover_k
    original_run = subprocess.run
    def record_run(*args, **kwargs):
        result = original_run(*args, **kwargs)
        (O / 'native-returncode.json').write_text(json.dumps(dict(returncode=result.returncode)))
        return result
    subprocess.run = record_run
    k, blob = discover_k(deck, str(cards), str(binary), play=json.loads(profile.read_text())['value_play'])
    (O / 'discovery-output.txt').write_text(blob)
    (O / 'discovery-result.json').write_text(json.dumps(dict(k=k, finished=now()), indent=2)+'\n')
    assert json.loads((O / 'native-returncode.json').read_text())['returncode'] == 0
    assert k is not None
    print(json.dumps(dict(k=k, finished=now())), flush=True)
    sys.exit(0)

assert not O.exists(), 'Preserve every attempt'
assert subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=W,text=True).strip() == '82fe9c4cabdb79991b4363ecc66f38fd036751fb'
assert not subprocess.check_output(['git','status','--porcelain','--','src','test','scripts','decks/Donate'],cwd=W,text=True).strip()
assert sha(binary) == '01eacbfdba5013dede42bb3e1856a98cd807905e823b0aa2b279b543aa78b98e'
assert sha(policy) == '3a058e56b9576b4aa0716348c79c997e97f3af9851d3c1470d15cb01f65c0c4e'
assert json.loads(profile.read_text())['value_play'] == dict(mull_gen_depth=1,mull_gen_budget_ms=1)
H = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
O.mkdir(parents=True)
pins = {str(p):sha(p) for p in (Path(__file__),binary,deck,profile,policy,cards,W/'scripts/mullgen_finalize.py',H,W/'src/ai/data/heuristic_defaults.env')}
starttime = lambda pid: Path('/proc/'+str(pid)+'/stat').read_text().split(') ',1)[1].split()[19]
r = dict(owner='/root',pid=os.getpid(),driver_starttime=starttime(os.getpid()),started=now(),stage='WAIT_BIG_LOCK',pins=pins,source='82fe9c4cabdb79991b4363ecc66f38fd036751fb',workers=int(subprocess.check_output(['nproc'],text=True)),whole_cap_gib=12,peak_bytes=0,adopted=False,expected_k_unproven=[17,18],generation_started=False)
def save():
    temp=O/'receipt.tmp'
    temp.write_text(json.dumps(r,indent=2)+'\n')
    temp.replace(O/'receipt.json')
def memory():
    return {k.rstrip(':'):int(v)*1024 for k,v,*_ in (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env.update(MTG_RSS_CAP_GB='12',MTG_HEURISTIC_DEFAULTS_FILE=str(W/'src/ai/data/heuristic_defaults.env'))
save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock,fcntl.LOCK_EX)
    assert all(sha(Path(p))==value for p,value in pins.items())
    m=memory()
    assert m['MemAvailable']>16*1024**3 and m['SwapFree']>10*1024**3
    child=None
    try:
        with (O/'worker.stdout').open('w') as out,(O/'worker.stderr').open('w') as err:
            child=subprocess.Popen([sys.executable,'-u',str(Path(__file__).resolve()),'--worker'],cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
            child_start=starttime(child.pid)
            r.update(child_pid=child.pid,child_starttime=child_start,stage='RUNNING_CANONICAL_NATIVE_DISCOVERY')
            save()
            print(json.dumps(r),flush=True)
            identities={}
            while child.poll() is None:
                members=guard.session_members(child.pid)
                for member in members:
                    identities[str(member['pid'])]=member['starttime']
                used=sum(member['rss_bytes']+member['swap_bytes'] for member in members)
                m=memory()
                r.update(observed=now(),bytes=used,peak_bytes=max(used,r['peak_bytes']),observed_session_identities=identities,host_available_bytes=m['MemAvailable'])
                save()
                if used>12*1024**3 or m['MemAvailable']<4*1024**3 or m['SwapFree']<10*1024**3:
                    r['guard_fired']=now()
                    raise RuntimeError('Discovery resource guard')
                time.sleep(.5)
            r.update(returncode=child.wait(),finished=now())
            assert r['returncode']==0
        assert not guard.session_members(child.pid)
        assert all(sha(Path(p))==value for p,value in pins.items())
        r.update(stage='NATIVE_DISCOVERY_TERMINAL_REQUIRES_REVIEW',result=json.loads((O/'discovery-result.json').read_text()))
        save()
        print(json.dumps(r),flush=True)
    except BaseException:
        if child is not None:
            r['cleanup_signalled']=guard.signal_owned_session(child.pid,child_start,signal.SIGKILL)
            child.wait()
        r.update(stage='FAILED_PRESERVED_REQUIRES_REVIEW',finished=now())
        save()
        raise
