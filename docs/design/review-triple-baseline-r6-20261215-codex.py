"""Strict terminal review only; never starts an engine or manufactures a profile."""
import datetime
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET

P = Path('/workspaces/MagicDeckTester')
R = P / '.claude/worktrees/triple-viewer-readiness-codex'
O = P / 'logs/Triple_Triad_viewer/baseline-profile-r6-20261215'
PROFILE = R / 'decks/Triple Triad/Triple Triad.profile.json'
HELPER = P / 'build/scratch/claude-triple-fold/rb/combined-source-20261214/revised-top-family-r2/session_guard.py'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
git = lambda *args: subprocess.check_output(['git', *args], cwd=R, text=True).strip()
if '--review' not in sys.argv:
    print('PREPARED_NOT_REVIEWED: requires normal complete R6 terminal and actual profile')
    sys.exit(0)

receipt = json.loads((O / 'receipt.json').read_text())
assert receipt['stage'] == 'COMPLETE_BASELINE_REQUIRES_REVIEW'
assert receipt['returncode'] == 0 and 'guard_fired' not in receipt
assert receipt['recipe'] == {'games': 1000, 'depth': 5, 'budget_ms': 20,
                            'seed': 2215001, 'max_turns': 8,
                            'hand_score_gate': 'NO_GATE', 'keep': 'static_default'}
assert receipt['actual_nproc'] == 4 and receipt['machine_nproc'] == 32
assert receipt['environment'] == {'MTG_RSS_CAP_GB': '12'}
assert receipt['peak_committed_bytes'] < 12 * 1024**3
assert receipt['trees'] == {'src': '6b63bd916d387fd7efb42ac3a848d19021efab8b',
                            'scripts': 'f7346342062bc4fc5d530ab0f7f9f4934c4eda46'}
assert {k: git('rev-parse', 'HEAD:' + k) for k in receipt['trees']} == receipt['trees']
assert not git('status', '--porcelain', '--', 'src', 'scripts', 'references')
assert receipt['boot_id'] == Path('/proc/sys/kernel/random/boot_id').read_text().strip()
assert sha(HELPER) == '5b4ae8de7694d325c289362fd0e941bba34fd24132034f920d3daaf2cb94457c'
spec = importlib.util.spec_from_file_location('review_guard', HELPER)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)
assert not guard.session_members(receipt['child_pid'])
for path, digest in receipt['pins'].items():
    assert sha(Path(path)) == digest, path

def load_strict(path):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, (path, 'duplicate JSON key', key)
            result[key] = value
        return result
    return json.loads(path.read_text(), object_pairs_hook=pairs,
                      parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))

analysis = load_strict(O / 'analysis.json')
profile = load_strict(PROFILE)
snapshot = Path(receipt['profile_snapshot'])
assert snapshot == O / PROFILE.name
assert PROFILE.read_bytes() == snapshot.read_bytes()
assert sha(PROFILE) == receipt['profile_sha256']
assert set(profile) == {'version', 'mulligan', 'card_scores', 'hand_score_threshold'}
assert profile['version'] == 1 and profile['hand_score_threshold'] == -1e18
assert profile['mulligan'] == {'min_lands': 1, 'max_lands': 5, 'min_playable': 0,
                               'stop_at': 4, 'curve_check': 'two_drop',
                               'bottom_order': 'count_first', 'required_pieces': [],
                               'min_color_sources': {}}
assert analysis['seed'] == 2215001 and analysis['deck_name'] == 'Triple Triad'
assert analysis['mulligan_profile'] == profile['mulligan']
assert analysis['card_scores'] == profile['card_scores']
assert analysis['hand_score_threshold'] == -1e18 and analysis['mulligan_flags'] == []
counts = {card.attrib['name']: int(card.attrib['number'])
          for card in ET.parse(PROFILE.with_suffix('').with_suffix('.cod')).findall("./zone[@name='main']/card")}
scores = profile['card_scores']
assert scores and len(scores) == receipt['scored_cards']
assert set(scores) <= set(counts)
for name, values in scores.items():
    assert 1 <= len(values) <= min(4, counts[name]), name
    assert all(type(value) in (int, float) and math.isfinite(value)
               and -8 <= value <= 8 for value in values), name
assert {p.name for p in PROFILE.parent.iterdir()} == {'Triple Triad.cod', 'Triple Triad.profile.json'}
stderr = (O / 'analysis.stderr').read_text()
progress = [int(n) for n in re.findall(r'Card-score progress: (\d+)/1000 games', stderr)]
# Worker logging can interleave adjacent completion milestones; require each once.
assert len(progress) == 20 and sorted(progress) == list(range(50, 1001, 50))
assert stderr.count('Card scores (1000 games, depth=5)') == 1
assert stderr.count('Profile written to decks/Triple Triad/Triple Triad.profile.json') == 1
assert stderr.count('Final hand-score threshold: -1e+18') == 1
assert not re.search(r'Warning: could not write|terminate called|Aborted|std::bad_alloc|RSS CAP|fatal', stderr, re.I)

review = {'reviewed': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'source': receipt['trees']['src'], 'scripts': receipt['trees']['scripts'],
          'normal_returncode': 0, 'exact_session_empty': True,
          'pins_verified': len(receipt['pins']), 'completion_milestones': progress,
          'profile_sha256': sha(PROFILE), 'scored_cards': len(scores),
          'unscored_cards': sorted(set(counts) - set(scores)),
          'baseline_profile_valid': True, 'generation_ready': False,
          'non_profile_gates': 'See current readiness handoff; this review covers baseline only',
          'output_pins': {p.name: sha(p) for p in
                          (O / 'receipt.json', O / 'analysis.json', O / 'analysis.stderr', snapshot)}}
with (O / 'terminal-reviewed.json').open('x') as stream:
    json.dump(review, stream, indent=2)
    stream.write('\n')
print(json.dumps(review))
