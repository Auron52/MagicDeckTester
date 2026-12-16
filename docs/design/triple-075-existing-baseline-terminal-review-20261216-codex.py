"""Review complete native baseline output after the documented driver capture gap."""
import datetime, hashlib, json, math, shutil
from pathlib import Path

P=Path('/workspaces/MagicDeckTester')
O=P/'logs/Triple_Triad_viewer/baseline-native-bank-07517454902c-oneworker-after-native15-census'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=json.loads((O/'receipt.json').read_text())
guardian=O/'recovery-guardian/receipt.json'; g=json.loads(guardian.read_text())
assert g['stage']=='ANALYZER_TERMINAL_EXIT_STATUS_CAPTURE_GAP_REQUIRES_REVIEW', g['stage']
assert not g.get('guard_fired') and not g['restarted']
assert old['source']==g['source']=='07517454902c77932a6e17e1bad31b72e413ded3'
assert old['recipe']==g['recipe'] and old['workers']==1
assert old['recipe']['games']==1000 and old['recipe']['seed']==2215001
assert old['recipe']['depth']==5 and old['recipe']['budget_ms']==20
assert not old['recipe']['exhaustive_mulligan']
assert not Path('/proc/519551').exists() and not Path('/proc/519575').exists()
assert not Path('/proc/'+str(g['pid'])).exists(), 'Wait for guardian to finish too'
assert sha(O/'receipt.json')==g['original_receipt_sha256']
assert all(sha(Path(p))==v for p,v in old['pins'].items())
stdout=O/'run.stdout'; stderr=O/'run.stderr'
result=json.loads(stdout.read_text()); log=stderr.read_text()
profile=O/'inputs/Triple Triad.profile.json'; generated=json.loads(profile.read_text())
assert result['seed']==2215001 and result['deck_name']=='Triple Triad'
assert generated['hand_score_threshold']==-1e18
assert generated['card_scores'] and generated['card_scores']==result['card_scores']
assert result['mulligan_profile']==generated['mulligan']
assert result['hand_score_threshold']==generated['hand_score_threshold']
assert all(isinstance(v,list) and v and all(math.isfinite(s) for s in v)
           for v in generated['card_scores'].values())
assert 'Card scores (1000 games, depth=5)' in log
assert 'Card-score progress: 1000/1000 games' in log
assert 'Done. Card-scores-only profile:' in log
assert 'Profile written to '+str(profile) in log
assert 'Warning: could not write' not in log and 'Error:' not in log
assert not list((O/'inputs').glob('*.keepmodel*')) and not list((O/'inputs').glob('*.value*'))
dest=O/'Triple Triad.profile.json'
if dest.exists(): assert dest.read_bytes()==profile.read_bytes()
else: shutil.copyfile(profile,dest)
review=dict(result='COMPLETE_1000_OUTPUT_VERIFIED_WITH_EXIT_STATUS_CAPTURE_GAP',
            reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),
            source=old['source'], games=1000, source_pins_unchanged=True,
            processes_absent=True, guardian_returned_without_resource_stop=True,
            analyzer_returncode=None, analyzer_returncode_capture_available=False,
            restarted=False, adopted=False, profile_sha256=sha(profile),
            peak_bytes=g['peak_bytes'], original_receipt_sha256=sha(O/'receipt.json'),
            guardian_receipt_sha256=sha(guardian), stdout_sha256=sha(stdout),
            stderr_sha256=sha(stderr), reviewer_sha256=sha(Path(__file__)))
out=O/'terminal-reviewed.json'; assert not out.exists(), 'Preserve existing review'
out.write_text(json.dumps(review,indent=2)+'\n'); print(json.dumps(review))
