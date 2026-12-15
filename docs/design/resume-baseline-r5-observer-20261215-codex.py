"""Restore monitoring of the exact surviving R5 child; never restart its games."""
import datetime, hashlib, importlib.util, json, os, shutil, signal, time
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
O = P / 'logs/Triple_Triad_viewer/baseline-profile-r5-20261215'
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
receipt = O / 'receipt.json'
r = json.loads(receipt.read_text())
pid, start = r['child_pid'], r['child_starttime']
assert pid == 685143 and start == '78717886'
assert not Path('/proc/685076').exists(), 'Original driver returned; do not duplicate monitoring'
helper = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
spec = importlib.util.spec_from_file_location('guard', helper)
guard = importlib.util.module_from_spec(spec); spec.loader.exec_module(guard)
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
def save():
    tmp = receipt.with_suffix('.json.tmp'); tmp.write_text(json.dumps(r, indent=2)+'\n'); tmp.replace(receipt)
def stat():
    p = Path(f'/proc/{pid}/stat')
    return p.read_text().split(') ', 1)[1].split() if p.exists() else None
s = stat(); assert s and s[19] == start and s[0] != 'Z'
r['original_driver'] = {'pid': r['pid'], 'starttime': r['driver_starttime'],
    'last_observed': r['last_observed'], 'state': 'MISSING_AFTER_TOOL_SESSION_LOSS_CHILD_SURVIVED'}
r.update(pid=os.getpid(), driver_starttime=Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
         backup='/root/continuity_backup_v2', monitoring_restored=now(),
         monitoring_gap='Original driver last observed12:07:24; root found exact child still live and adopted monitoring without restarting. Unsampled peak and exit status cannot be inferred.')
save(); print('READY exact R5 child monitor restored', flush=True)
for p, digest in r['pins'].items():
    assert sha(Path(p)) == digest, p
while True:
    s = stat()
    if s is None or s[0] == 'Z':
        r.update(process_finished=now(), terminal_proc_stat=s,
                 returncode=(int(s[49]) >> 8) if s and int(s[49]) & 127 == 0 else None)
        break
    assert s[19] == start, 'PID reused'
    members = guard.session_members(pid)
    mem = {a.rstrip(':'): int(b)*1024 for a,b,*_ in
           (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
    used = sum(m['rss_bytes']+m['swap_bytes'] for m in members)
    r.update(last_observed=now(), committed_bytes=used,
             host_available_bytes=mem['MemAvailable'], host_swap_free_bytes=mem['SwapFree'],
             host_disk_free_bytes=shutil.disk_usage(P).free)
    r['peak_committed_bytes'] = max(r['peak_committed_bytes'], used)
    if used > 12*1024**3 or mem['MemAvailable'] < 4*1024**3 or mem['SwapFree'] < 10*1024**3 or shutil.disk_usage(P).free < 4*1024**3:
        r.update(stage='GUARD_STOP_PRESERVE', guard_fired=now()); save()
        guard.signal_owned_session(pid, start, signal.SIGKILL)
        raise RuntimeError('Restored exact-session resource guard; preserve for review')
    save(); time.sleep(.5)
profile = R / 'decks/Triple Triad/Triple Triad.profile.json'
for p, digest in r['pins'].items(): assert sha(Path(p)) == digest, p
if r['returncode'] != 0:
    r.update(stage='TERMINAL_REQUIRES_REVIEW_EXIT_STATUS_UNPROVEN', finished=now()); save()
    raise RuntimeError('Cannot claim successful original child exit')
result = json.loads((O/'analysis.json').read_text()); data = json.loads(profile.read_text())
assert result['seed'] == 2215001 and data['hand_score_threshold'] == -1e18
assert data['card_scores'] and data['card_scores'] == result['card_scores']
stderr = (O/'analysis.stderr').read_text()
assert 'Card scores (1000 games, depth=5)' in stderr and 'Profile written to ' in stderr
assert 'Warning: could not write' not in stderr
shutil.copyfile(profile, O/profile.name)
r.update(stage='COMPLETE_BASELINE_REQUIRES_REVIEW', finished=now(),
         profile_sha256=sha(profile), profile_snapshot=str(O/profile.name),
         scored_cards=len(data['card_scores']))
save(); print(json.dumps({k:v for k,v in r.items() if k != 'pins'}), flush=True)
