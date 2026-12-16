"""Restore the original resource guard around the existing baseline, without restarting it."""
import datetime, fcntl, hashlib, importlib.util, json, os, signal, shutil, time
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
O = P/'logs/Triple_Triad_viewer/baseline-native-bank-07517454902c-oneworker-after-native15-census'
G = O/'recovery-guardian'
G.mkdir(exist_ok=False)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
old = json.loads((O/'receipt.json').read_text())
assert old['stage'] == 'RUNNING_BASELINE' and old['child_pid'] == 519575
assert old['child_starttime'] == '9945597' and old['pid'] == 519551
assert not Path('/proc/519551').exists(), 'Original driver must really be absent'
H = P/'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
assert sha(H) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('guard', H)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
def alive():
    try:
        fields = Path('/proc/519575/stat').read_text().split(') ', 1)[1].split()
        return fields[19] == '9945597' and fields[0] != 'Z'
    except FileNotFoundError:
        return False
assert alive(), 'Attach only to the exact existing analyzer'
assert all(sha(Path(p)) == v for p, v in old['pins'].items())
r = dict(owner='continuity_backup/replacement_standby', pid=os.getpid(), started=now(),
         stage='ATTACHING_EXISTING_BASELINE', analyzer_pid=519575, analyzer_start='9945597',
         original_driver_missing=True, original_exit_status_capture_available=False,
         original_receipt_sha256=sha(O/'receipt.json'), peak_bytes=old['peak_bytes'],
         source=old['source'], recipe=old['recipe'], pins=old['pins'], restarted=False,
         adopted=False)
def save():
    t=G/'receipt.tmp'; t.write_text(json.dumps(r, indent=2)+'\n'); t.replace(G/'receipt.json')
save()
with (P/'build/scratch/claude_box.lock').open('a') as lock:
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    r['stage']='GUARDING_EXISTING_BASELINE'; save()
    while alive():
        m={k.rstrip(':'):int(v)*1024 for k,v,*_ in
           (s.split() for s in Path('/proc/meminfo').read_text().splitlines())}
        used=sum(x['rss_bytes']+x['swap_bytes'] for x in guard.session_members(519575))
        r.update(observed=now(), bytes=used, host_available_bytes=m['MemAvailable'])
        r['peak_bytes']=max(used,r['peak_bytes']); save()
        if (used > 12*1024**3 or m['MemAvailable'] < 4*1024**3 or
            m['SwapFree'] < 10*1024**3 or shutil.disk_usage(P).free < 4*1024**3):
            r['guard_fired']=now()
            r['guard_signalled']=guard.signal_owned_session(519575,'9945597',signal.SIGKILL)
            r['stage']='ACTUAL_OWN_RESOURCE_STOP_REQUIRES_REVIEW'; save(); break
        time.sleep(1)
    else:
        r.update(stage='ANALYZER_TERMINAL_EXIT_STATUS_CAPTURE_GAP_REQUIRES_REVIEW', finished=now())
        save()
