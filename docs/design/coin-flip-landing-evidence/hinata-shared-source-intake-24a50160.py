"""Narrow, reproducible Hinata carry proof across the exact shared source intake."""
from pathlib import Path
import gzip
import hashlib
import json
import subprocess
import xml.etree.ElementTree as ET

p = Path(__file__).resolve().parent
w = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-soulfire-final')
oldw = Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-soulfire-dev')
study = p.parent / 'hinata-red-quality-v8'
def git(*args):
    return subprocess.check_output(['git', *args], cwd=w)
def sha(data):
    return hashlib.sha256(data).hexdigest()
source = git('rev-parse', 'HEAD:src').decode().strip()
assert source == '24a50160031bf80ac78a1d76aec496159cbafc8e'
assert not git('status', '--porcelain', '--untracked-files=no', '--', 'src', 'decks/Hinata').strip()
assert git('rev-parse', 'dd89a4a10:src').decode().strip() == 'f66eeff4c60ce409358aa0d96ffb418ef6df233b'
subprocess.run(['python3', str(p.parent / 'hinata-nonhinata-equivalence-d98ed1f3/verify.py')], check=True, stdout=subprocess.DEVNULL)
assert not git('diff', '--name-only', 'd37569a12', 'HEAD', '--', 'decks/Hinata', 'scripts', 'tools', 'build.sh', 'CMakeLists.txt', 'cmake').strip()
assert git('diff', '--name-only', 'd37569a12', 'HEAD', '--', 'src').decode().splitlines() == [
    'src/ai/AIEngine.cpp', 'src/ai/MulliganProfile.h', 'src/ai/MulliganProfileIO.h',
    'src/ai/TurnSolver.cpp', 'src/ai/TurnSolver.h', 'src/ai/ValueArm.h']
patches = []
for original, copied in [('d99fd12fb', 'd921a089e'), ('473d24441', 'fd927b453'), ('488473ff3', '350a4e245')]:
    def patch_id(commit):
        raw = git('show', '--format=', commit, '--', 'src')
        return subprocess.check_output(['git', 'patch-id', '--stable'], input=raw).split()[0].decode()
    assert patch_id(original) == patch_id(copied)
    patches.append(dict(shared=original, copied=copied, patch_id=patch_id(original)))
inputs = {}
for name in git('ls-tree', '-r', '--name-only', 'dd89a4a10', '--', 'decks/Hinata').decode().splitlines():
    expected = git('show', 'dd89a4a10:' + name)
    assert expected == (w / name).read_bytes() == (oldw / name).read_bytes()
    inputs[name] = sha(expected)
profile = json.loads((w / 'decks/Hinata/Hinata.profile.json').read_text())
value = json.loads((w / 'decks/Hinata/Hinata.value.json').read_text())
assert not profile.get('keep_table_alias') and not profile.get('mulligan',{}).get('keep_table_alias')
assert value['value_play']['ladder'] == 'emulated'
assert value['value_play'].get('sampled_gate', 0) == 0
assert 'sparse_aspiration' not in value['value_play']
assert '_pbc' not in 'decks/Hinata/Hinata.value.json'
tablepath = w / 'decks/Hinata/Hinata.keepmodel.exhaustive.profile.json.gz'
assert sha(tablepath.read_bytes()) == '980e328c4d35b56644aa3b65d1e2343a74620b5b3f736e2f57d729b849bf9292'
table = json.load(gzip.open(tablepath, 'rt'))['exhaustive_keep']
buckets = table['buckets']
name_to_bucket = {name: i for i, bucket in enumerate(buckets) for name in bucket}
assert len(name_to_bucket) == sum(map(len, buckets))
capacity = [0] * len(buckets)
for card in ET.parse(w / 'decks/Hinata/Hinata.cod').find("zone[@name='main']"):
    capacity[name_to_bucket[card.attrib['name']]] += int(card.attrib['number'])
assert sum(capacity) == 60
seen = set()
for entry in table['entries']:
    comp = tuple(entry['comp'])
    assert len(comp) == len(buckets) and sum(comp) == 7 and comp not in seen
    assert all(0 <= n <= capacity[i] for i, n in enumerate(comp))
    assert len(entry['keep']) == 14 and all(v in (0, 1) for v in entry['keep'])
    bottom = entry['bottom_keep']
    assert len(bottom) == 14
    assert all(len(row) == len(buckets) and sum(row) == 7 - i // 2
               and all(0 <= n <= comp[j] for j, n in enumerate(row)) for i, row in enumerate(bottom))
    seen.add(comp)
composition = [0] * len(buckets)
possible = 0
def enumerate_compositions(i, remaining):
    global possible
    if i == len(buckets) - 1:
        if remaining <= capacity[i]:
            composition[i] = remaining
            possible += 1
            assert tuple(composition) in seen
        return
    for n in range(min(remaining, capacity[i]) + 1):
        composition[i] = n
        enumerate_compositions(i + 1, remaining - n)
enumerate_compositions(0, 7)
assert possible == len(seen) == 431144
assert table['max_mull'] == 6 and table['bottoming_enabled'] is True
capture = json.loads((p / 'baseline-runtime-environment.json').read_text())
env = capture['environment']
assert not {'MTG_EXHAUSTIVE_PROFILE', 'MTG_EXHAUSTIVE_BOTTOM', 'MTG_BP_SCRATCH_KEEP', 'MTG_VALUE_PROFILE'} & set(env)
defaults = (w / 'src/ai/data/heuristic_defaults.env').read_text()
assert not any(line.startswith(k + '=') for k in ('MTG_EXHAUSTIVE_PROFILE', 'MTG_EXHAUSTIVE_BOTTOM', 'MTG_BP_SCRATCH_KEEP', 'MTG_VALUE_PROFILE') for line in defaults.splitlines())
paired = json.loads((study / 'grouped-manifest.json').read_text())['jobs']
assert len(paired) == 52
for job in paired:
    assert job['deck'] == 'decks/Hinata/Hinata.cod' and job['profile'] == 'decks/Hinata/Hinata.profile.json'
    assert not {'exhaustive_profile', 'exhaustive_bottom', 'forced_mulligan', 'forced_hand'} & set(job)
    assert set(job['flags']) == {'MTG_ORCHARD_PREFIX_STATE_FOLD', 'MTG_HINATA_ORCHARD_JOINT_EVAL', 'MTG_STUFFY_ORCHARD_HOLD_EVAL'}
anchors = {
    'src/runner/BatchRunner.cpp': 'ProfileCache::load attaches the unchanged presence-gated exhaustive sidecar; no perjob overrides in these jobs.',
    'src/ai/MulliganProfileIO.h': 'AttachExhaustiveSidecar resolves the exact .gz; no environment disable, alias or override.',
    'src/ai/AIEngine.cpp': 'Initial game cache clear precedes pure KeepHand/KeepFloor; complete DecideBottom returns before any trial rollout. Postclear therefore clears empty caches.',
    'src/ai/DecisionProviders.h': 'HinataProvider has no KeepFloor override; inherited default is Undecided.',
    'src/ai/DecisionProvider.h': 'Base KeepFloor returns Undecided without searching.',
    'src/ai/ExhaustiveKeepPolicy.h': 'Decide/DecideBottom consume the validated complete rows.',
    'src/ai/TurnSolver.cpp': 'Empty-cache clear only advances spsx generation (memo scope, not key/order) and diagnostic bplibcheck game stamp; scratchkeep is OFF. Work counters are preserved.',
}
report = dict(status='PASS narrowly conditioned normal-Hinata source/input equivalence; no new runtime or adoption',
              baseline_source='f66eeff4c60ce409358aa0d96ffb418ef6df233b', new_source=source,
              shared_patches=patches, possible_seven_card_bucket_compositions=possible,
              validated_bottom_rows=possible * 14, input_sha256=inputs,
              actual_old_environment=capture,
              audited_source_anchors={name: dict(sha256=sha((w / name).read_bytes()), reasoning=reason) for name, reason in anchors.items()},
              allowed='Only complete actual f66 joint0 normal-Hinata outcome/unit streams at identical declared jobs/flags/sidecars. Existing d98 proof covers provider0 reachability and legacy signature input inertness; this proof adds the exact shared source intake.',
              limits='No carry of joint1 candidate outcomes, Coin, other decks, external chooser paths, modified/disabled exhaustive tables, wall/CPU speed claims, global detector claims, production omissions, GT or shared integration acceptance.')
(p / 'receipt.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({k: v for k, v in report.items() if k not in ('input_sha256', 'audited_source_anchors', 'actual_old_environment')}, indent=2))
