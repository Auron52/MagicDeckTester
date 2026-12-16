"""Read-only ownership/input audit for the post-compaction readiness chain."""
import datetime, hashlib, json, shutil, subprocess
from pathlib import Path

P = Path('/workspaces/MagicDeckTester')
R = P/'.claude/worktrees/triple-viewer-readiness-codex'
B = P/'build/scratch/claude-triple-fold/rb'
now = datetime.datetime.now(datetime.timezone.utc)
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
def git(root, *args):
    return subprocess.check_output(['git',*args],cwd=root,text=True).strip()
def identity(pid,start,sid=None):
    s = Path(f'/proc/{pid}/stat').read_text().split(') ',1)[1].split()
    assert s[0]!='Z' and s[19]==str(start),(pid,start)
    if sid is not None: assert int(s[3])==sid,(pid,sid,s[3])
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
primary_trees={k:git(P,'rev-parse','HEAD:'+k) for k in trees}
manual_delivery_path=B/'primary-manual-reference-access-20261216/after.json'
manual_delivery=None
if manual_delivery_path.exists():
    manual_delivery=json.loads(manual_delivery_path.read_text())
    assert manual_delivery['stage']=='MANUAL_REFERENCE_ACCESS_DELIVERED_PROFILE_PENDING'
    assert manual_delivery['head']=='2faffade4246cdd45c0ea5e015860e9a5d2a2cc9'
    assert primary_trees==dict(src=trees['src'],test='fc2c135fe83d27a431c3e32c4586bef12b32e525',scripts=trees['scripts'])
    assert git(P,'rev-parse','HEAD:tools/play')==git(P,'rev-parse','2faffade4:tools/play')
    assert manual_delivery['viewer_unchanged'] and manual_delivery['all_reference_hashes_preserved']
    assert manual_delivery['manual_client']['returncode']==0
    assert manual_delivery['reference_files_unchanged']==1125
    for path,digest in manual_delivery['protected'].items(): assert sha(P/path)==digest,path
else:
    assert primary_trees==trees,primary_trees
landing=json.loads((B/'primary-viewer-landing-20261216/after.json').read_text())
assert landing['protected_bytes_preserved'] and landing['tracked_runtime_and_references_clean']
for name,digest in landing['protected'].items(): assert sha(P/name)==digest,name
viewer=json.loads((B/'primary-viewer-landing-20261216/server-identity.json').read_text())
identity(viewer['pid'],viewer['starttime'])
assert Path(f"/proc/{viewer['pid']}/cwd").resolve()==P
receipt = P/'logs/Triple_Triad_viewer/baseline-profile-r6-20261215/receipt.json'
d=json.loads(receipt.read_text())
live_owners=[]
for path,digest in d['pins'].items(): assert sha(Path(path))==digest,path
if d['stage']=='RUNNING_STANDARD_BASELINE_PROFILE':
    live_owners.append('triple_baseline_r6')
    identity(d['pid'],d['driver_starttime']);identity(d['child_pid'],d['child_starttime'],d['child_pid'])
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
else:
    raise AssertionError(('Unknown baseline stage',d['stage']))
review=json.loads((P/'logs/Triple_Triad_viewer/combined-all-references-r2-20261215/terminal-reviewed.json').read_text())
assert review['full_reference_gate_pass'] and review['source']==trees['src'] and review['checker_test']==trees['test']
assert review['all_gating_failure_counts']==review['shuffle_and_mull_drift']==0
assert review['references']==1102
donate=None
donate_phase=None
for phase in ('settings','scout','generate'):
    phase_path=P/'logs/Donate_mullgen/fallback-20261215'/phase/'receipt.json'
    if phase_path.exists():
        donate=json.loads(phase_path.read_text()); donate_phase=phase
if donate:
    D=P/'.claude/worktrees/donate-mulligan-20261215-codex'
    assert {k:git(D,'rev-parse','HEAD:'+k) for k in donate['trees']}==donate['trees']
    assert not git(D,'status','--porcelain','--','src','test','scripts','references')
    for path,digest in donate['pins'].items(): assert sha(Path(path))==digest,path
    if donate['stage'].startswith('RUNNING_'):
        live_owners.append('donate')
        identity(donate['pid'],donate['driver_starttime'])
        identity(donate['child_pid'],donate['child_starttime'],donate['child_pid'])
        assert (now-datetime.datetime.fromisoformat(donate['last_observed'])).total_seconds()<15
        assert donate['committed_bytes']<=14*1024**3 and donate['host_available_bytes']>=4*1024**3
        assert donate['host_swap_free_bytes']>=10*1024**3
        assert min(donate['host_disk_free_bytes'],donate['build_disk_free_bytes'])>=4*1024**3
    else:
        expected_donate_stage=('CANONICAL_GENERATE_RETURNED_ZERO_REQUIRES_EVIDENCE_REVIEW'
                               if donate_phase=='generate' else 'COMPLETE_'+donate_phase.upper())
        assert donate['stage']==expected_donate_stage,donate['stage']
        assert donate.get('returncode')==0 and not donate.get('guard_fired'),donate['stage']
        for key in ('pid','child_pid'): assert not Path('/proc/'+str(donate[key])).exists(),key
        for proc in Path('/proc').iterdir():
            if not proc.name.isdigit(): continue
            try: fields=(proc/'stat').read_text().split(') ',1)[1].split()
            except (FileNotFoundError,ProcessLookupError): continue
            assert fields[0]=='Z' or int(fields[3])!=donate['child_pid'],proc
prepared_phases={}
for name,path in (
    ('coin_both',P/'logs/Coin_Flip_generation/combined-both-20261215/receipt.json'),
    ('coin_overnight',P/'logs/Coin_Flip_generation/combined-overnight-20261215/receipt.json'),
    ('coin_tiebreak',P/'logs/Coin_Flip_generation/combined-tiebreak-20261215/receipt.json'),
    ('coin_tiebreak_memory_r2',P/'logs/Coin_Flip_generation/combined-tiebreak-memory-r2-20261215/receipt.json'),
    ('triple_native_isolation',P/'logs/Triple_Triad_viewer/native-memory-isolation-20261215/receipt.json')):
    if not path.exists(): continue
    phase=json.loads(path.read_text())
    assert phase['trees']==trees,(name,phase['trees'])
    for pinned,digest in phase['pins'].items(): assert sha(Path(pinned))==digest,(name,pinned)
    if name=='triple_native_isolation':
        assert not phase['profile_adoptable'] and not phase['baseline_recipe']
        assert not phase['whole_r6_peak_reproduced'] and phase['workers']==1
        for pinned,digest in phase['sibling_pins'].items(): assert sha(Path(pinned))==digest,pinned
    if phase['stage'].startswith('RUNNING_'):
        live_owners.append(name)
        identity(phase['pid'],phase['driver_starttime'])
        identity(phase['child_pid'],phase['child_starttime'],phase['child_pid'])
        assert (now-datetime.datetime.fromisoformat(phase['last_observed'])).total_seconds()<15
        assert phase['committed_bytes']<=14*1024**3
        current_mem={a.rstrip(':'):int(b)*1024 for a,b,*_ in
                     (line.split() for line in Path('/proc/meminfo').read_text().splitlines())}
        assert current_mem['MemAvailable']>=4*1024**3 and current_mem['SwapFree']>=10*1024**3
        assert min(shutil.disk_usage(P).free,shutil.disk_usage(P/'build').free)>=4*1024**3
    else:
        expected=('DIAGNOSTIC_TERMINATED_REQUIRES_REVIEW' if name=='triple_native_isolation'
                  else 'CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW')
        resource_stop=name=='coin_tiebreak' and phase['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY'
        user_retirement=name=='coin_tiebreak_memory_r2' and phase['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY'
        if user_retirement:
            reviewed=P/'logs/Coin_Flip_generation/combined-reviews-20261215/tiebreak-user-priority-retirement/terminal-reviewed.json'
            assert sha(reviewed)=='1de7c5ef04efac3cd1c5a7a3eeb3024d19bfb02b4e0f551817693944894f9287'
            verdict=json.loads(reviewed.read_text())
            assert verdict['stage']=='INTENTIONAL_USER_PRIORITY_RETIREMENT' and verdict['owned_session_empty']
            assert not verdict['quality_review_passed'] and not verdict['physical_complete']
            assert verdict['archived_files']['receipt.json']['sha256']==sha(path)
            assert not phase.get('guard_fired')
        elif resource_stop:
            reviewed=P/'logs/Coin_Flip_generation/combined-reviews-20261215/tiebreak-memory-stop/terminal-reviewed.json'
            assert sha(reviewed)=='9f7d15d3991747a90af7cecc0099a8177944d01c1c6dd555294d67ac9d37c765'
            verdict=json.loads(reviewed.read_text())
            assert verdict['resource_review_passed'] and not verdict['quality_review_passed']
            assert verdict['receipt_sha256']==sha(path)
            assert verdict['proceed_to']=='tiebreak_memory_r2' and verdict['partial_reuse_approved'] is False
            assert phase['guard_fired'] and not phase['foreign_companions']
            assert phase['peak_committed_bytes']==15033159680>14*1024**3
        else:
            assert phase['stage']==expected,(name,phase['stage'])
            if name!='triple_native_isolation':
                assert phase['returncode'] in ((0,1) if name in ('coin_both','coin_overnight') else (0,))
                assert not phase.get('guard_fired')
        for key in ('pid','child_pid'): assert not Path('/proc/'+str(phase[key])).exists(),(name,key)
        for proc in Path('/proc').iterdir():
            if not proc.name.isdigit(): continue
            try: fields=(proc/'stat').read_text().split(') ',1)[1].split()
            except (FileNotFoundError,ProcessLookupError): continue
            assert fields[0]=='Z' or int(fields[3])!=phase['child_pid'],(name,proc)
    prepared_phases[name]={k:v for k,v in phase.items() if k not in ('pins','sibling_pins')}
actual_profile_path=P/'logs/Triple_Triad_viewer/baseline-lifetime-r7-20261216/receipt.json'
actual_profile=None
if actual_profile_path.exists():
    actual_profile=json.loads(actual_profile_path.read_text())
    assert actual_profile['source']=='4030ae94203cc511537025efaf89959e366d53dc'
    assert actual_profile['recipe']==dict(games=1000,depth=5,budget_ms=20,max_turns=8,
                                        seed=2215001,keep='static_default',hand_score_gate='NO_GATE')
    assert not actual_profile['exhaustive_mulligan_or_valueleaf_generation']
    for pinned,digest in actual_profile['pins'].items(): assert sha(Path(pinned))==digest,pinned
    if actual_profile['stage']=='RUNNING_STANDARD_BASELINE_PROFILE':
        live_owners.append('triple_actual_profile_r7')
        assert actual_profile['pid']==296312
        identity(actual_profile['pid'],'7291707')
        identity(actual_profile['child_pid'],actual_profile['child_starttime'],actual_profile['child_pid'])
        assert (now-datetime.datetime.fromisoformat(actual_profile['last_observed'])).total_seconds()<15
        assert actual_profile['actual_workers']==4 and actual_profile['committed_bytes']<=14*1024**3
        assert actual_profile['host_available_bytes']>=4*1024**3
        assert actual_profile['host_swap_free_bytes']>=10*1024**3 and actual_profile['host_disk_free_bytes']>=4*1024**3
    elif actual_profile['stage']=='COMPLETE_BASELINE_REQUIRES_REVIEW':
        assert actual_profile['baseline_complete'] and actual_profile['returncode']==0
        assert sha(actual_profile_path.parent/'Triple Triad.profile.json')==actual_profile['profile_sha256']
    elif actual_profile['stage']=='FAILED_PRESERVED_NO_AUTO_RETRY':
        terminal=json.loads(actual_profile_path.with_name('resource-reviewed.json').read_text())
        assert terminal['stage']=='RESOURCE_STOP_REVIEWED_NO_AUTO_RETRY'
        assert terminal['source']==actual_profile['source']
        assert terminal['all_pins_exact'] and terminal['exact_session_empty'] and terminal['driver_absent']
        assert terminal['profile_absent'] and not terminal['baseline_complete'] and not terminal['partial_reuse']
        assert terminal['own_bytes']==15052828672>terminal['cap_bytes']==14*1024**3
        assert not actual_profile['baseline_complete']
        for key in ('pid','child_pid'): assert not Path('/proc/'+str(actual_profile[key])).exists(),key
        for proc in Path('/proc').iterdir():
            if not proc.name.isdigit(): continue
            try: fields=(proc/'stat').read_text().split(') ',1)[1].split()
            except (FileNotFoundError,ProcessLookupError): continue
            assert fields[0]=='Z' or int(fields[3])!=actual_profile['child_pid'],proc
        assert not (actual_profile_path.parent/'Triple Triad.profile.json').exists()
        assert not (actual_profile_path.parent/'inputs/Triple Triad.profile.json').exists()
    else:
        raise AssertionError(('Actual profile requires owner review',actual_profile['stage']))
coin_checkpoint=P/'.claude/worktrees/coin-generation-ready-20261216-codex'
coin_ready_path=coin_checkpoint/'docs/design/coin-generation-readiness-20261216-codex.json'
coin_ready=None
if coin_ready_path.exists():
    coin_ready=json.loads(coin_ready_path.read_text())
    assert coin_ready['status']=='WAITING_TO_GENERATE_MULLIGAN_PROFILE' and coin_ready['generation_ready']
    assert coin_ready['source']=='6b63bd916d387fd7efb42ac3a848d19021efab8b'
    assert git(coin_checkpoint,'rev-parse','HEAD:src')==coin_ready['source']
    assert git(coin_checkpoint,'rev-parse','HEAD:test')==coin_ready['test']
    assert not git(coin_checkpoint,'status','--porcelain','--','src','test','scripts','references')
    for path,digest in coin_ready['references'].items():
        assert sha(coin_checkpoint/path)==digest and sha(P/path)==digest,path
    assert coin_ready['static_verification']['pass']
    assert not coin_ready['mulligan_generated'] and not coin_ready['value_leaf_generated']
    assert not coin_ready['retired_tiebreak_is_prerequisite']
assert len(live_owners)<=1,live_owners
audit={'observed':now.isoformat(),'owner':'/root','backup':'/root/postcompact_continuity_backup',
       'user_resume':'Compaction complete; continue autonomously overnight',
       'goal_control':'Existing root objective retained; API blocked label predates explicit user resume; no tool resume transition available',
       'trees':trees,'primary_trees':primary_trees,'pins_verified':len(d['pins']),'baseline_stage':d['stage'],
       'baseline_pid':d['pid'],'child_pid':d.get('child_pid'),
       'baseline_peak_bytes':d['peak_committed_bytes'],'timer_heartbeats':heartbeats,
       'prior_full_reference_gate':review,'viewer_stage':('PRIMARY_COIN_AVAILABLE_TRIPLE_MANUAL_REFERENCES_AVAILABLE_PROFILE_PENDING'
           if manual_delivery else 'PRIMARY_COIN_AVAILABLE_TRIPLE_PROFILE_PENDING'),
       'viewer':viewer,
       'manual_reference_delivery':manual_delivery,
       'closed_host_wakeup_verified':False,
       'donate_fallback':{k:v for k,v in donate.items() if k!='pins'} if donate else None,
       'prepared_phase_ownership':prepared_phases,'live_big_owners':live_owners,
       'triple_actual_profile_r7':{k:v for k,v in actual_profile.items() if k not in ('pins','pgo_receipt')} if actual_profile else None,
       'coin_waiting_checkpoint':str(coin_ready_path) if coin_ready else None,
       'ownership_audit_is_not_phase_quality_approval':True}
(B/'postcompact-owner-audit-20261215.json').write_text(json.dumps(audit,indent=2)+'\n')
print(json.dumps(audit))
