"""Read-only ownership/input audit for the post-compaction readiness chain."""
import datetime, hashlib, json, subprocess
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
R = P/'.claude/worktrees/triple-viewer-readiness-codex'
B = P/'build/scratch/claude-triple-fold/rb'
now = datetime.datetime.now(datetime.timezone.utc)
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
def git(root, *args):
    return subprocess.check_output(['git',*args],cwd=root,text=True).strip()
def identity(pid,start):
    s = Path(f'/proc/{pid}/stat').read_text().split(') ',1)[1].split()
    assert s[0]!='Z' and s[19]==str(start),(pid,start)
heartbeats = {}
for name in ('postcompact-root-status-20261215.json','standby-postcompact-20261215-heartbeat.json'):
    d = json.loads((B/name).read_text())
    stamp = d.get('observed') or d.get('observed_at') or d.get('utc')
    assert stamp and (now-datetime.datetime.fromisoformat(stamp)).total_seconds()<90,d
    identity(d['pid'],d['starttime'])
    heartbeats[name]=d
trees = {k:git(R,'rev-parse','HEAD:'+k) for k in ('src','test','scripts')}
assert trees=={'src':'6b63bd916d387fd7efb42ac3a848d19021efab8b',
              'test':'692dfb8df0f672d9c9ef5bc83499fa8b813c4826',
              'scripts':'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'},trees
assert not git(R,'status','--porcelain','--','src','test','scripts','references')
assert not git(P,'status','--porcelain','--','src','test','scripts','references')
receipt = P/'logs/Triple_Triad_viewer/baseline-profile-r6-20261215/receipt.json'
d=json.loads(receipt.read_text())
for path,digest in d['pins'].items(): assert sha(Path(path))==digest,path
if d['stage']=='RUNNING_STANDARD_BASELINE_PROFILE':
    identity(d['pid'],d['driver_starttime']);identity(d['child_pid'],d['child_starttime'])
    assert (now-datetime.datetime.fromisoformat(d['last_observed'])).total_seconds()<15
    assert d['committed_bytes']<=12*1024**3
    assert d['host_available_bytes']>=4*1024**3 and d['host_disk_free_bytes']>=4*1024**3
elif d['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY':
    terminal=json.loads(receipt.with_name('resource-reviewed.json').read_text())
    assert terminal['stage']=='RESOURCE_STOP_REVIEWED_NO_AUTO_RETRY'
    assert terminal['all_pins_exact'] and terminal['exact_session_empty'] and terminal['profile_absent']
    assert not (R/'decks/Triple Triad/Triple Triad.profile.json').exists()
    for key in ('pid','child_pid'):
        assert not Path('/proc/'+str(d[key])).exists()
review=json.loads((P/'logs/Triple_Triad_viewer/combined-all-references-r2-20261215/terminal-reviewed.json').read_text())
assert review['full_reference_gate_pass'] and review['source']==trees['src'] and review['checker_test']==trees['test']
assert review['all_gating_failure_counts']==review['shuffle_and_mull_drift']==0
assert review['references']==1102
donate=None
for phase in ('settings','scout','generate'):
    phase_path=P/'logs/Donate_mullgen/fallback-20261215'/phase/'receipt.json'
    if phase_path.exists(): donate=json.loads(phase_path.read_text())
if donate:
    D=P/'.claude/worktrees/donate-mulligan-20261215-codex'
    assert {k:git(D,'rev-parse','HEAD:'+k) for k in donate['trees']}==donate['trees']
    assert not git(D,'status','--porcelain','--','src','test','scripts','references')
    for path,digest in donate['pins'].items(): assert sha(Path(path))==digest,path
    if donate['stage'].startswith('RUNNING_'):
        identity(donate['pid'],donate['driver_starttime'])
        identity(donate['child_pid'],donate['child_starttime'])
        assert (now-datetime.datetime.fromisoformat(donate['last_observed'])).total_seconds()<15
        assert donate['committed_bytes']<=14*1024**3 and donate['host_available_bytes']>=4*1024**3
        assert donate['host_swap_free_bytes']>=10*1024**3
        assert min(donate['host_disk_free_bytes'],donate['build_disk_free_bytes'])>=4*1024**3
    else:
        assert donate.get('returncode')==0 and not donate.get('guard_fired'),donate['stage']
audit={'observed':now.isoformat(),'owner':'/root','backup':'/root/postcompact_continuity_backup',
       'user_resume':'Compaction complete; continue autonomously overnight',
       'goal_control':'Existing root objective retained; API blocked label predates explicit user resume; no tool resume transition available',
       'trees':trees,'pins_verified':len(d['pins']),'baseline_stage':d['stage'],
       'baseline_pid':d['pid'],'child_pid':d.get('child_pid'),
       'baseline_peak_bytes':d['peak_committed_bytes'],'timer_heartbeats':heartbeats,
       'prior_full_reference_gate':review,'viewer_stage':'STOPPED_PENDING_BASELINE_AND_PRIMARY_LANDING',
       'closed_host_wakeup_verified':False,
       'donate_fallback':{k:v for k,v in donate.items() if k!='pins'} if donate else None}
(B/'postcompact-owner-audit-20261215.json').write_text(json.dumps(audit,indent=2)+'\n')
print(json.dumps(audit))
