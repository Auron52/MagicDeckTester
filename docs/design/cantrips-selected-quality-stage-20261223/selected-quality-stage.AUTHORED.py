#!/usr/bin/env python3
"""Immutable quality INPUT stager only. No build, engine run, policy adoption or suite edit.

Accepts explicit ROOT-selected exact-source qualifications and a PASSED actual
preliminary Hinata PLAY gate. Existing quality manifests are prepared separately.
"""
import argparse
import datetime
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess

PRIMARY = Path('/workspaces/MagicDeckTester')
OUTC = PRIMARY / 'build/scratch/cantrips-analysis-20261222'
BASELINE = OUTC / 'baseline-profile'
FLAGS = ('MTG_CANTRIPS_BUCKETS', 'MTG_CANTRIPS_CANTRIP_PRUNE',
         'MTG_CANTRIPS_SCRY_PRUNE', 'MTG_CANTRIPS_REORDER_PRUNE')
PGO_STATUS = 'SELECTED_SOURCE_OFFICIAL_PGO_COMPLETE_NOT_POLICY_ADOPTED'
SCOPE = ('Quality INPUT snapshot only, original common provisional baseline profile. '
         'Four existing progressive prune arms only; independent response candidates '
         'require an explicitly revised quality recipe. No games, final profile, '
         'suite admission, acceptance, policy adoption or convergence certificate.')


def need(ok, message):
    if not ok:
        raise RuntimeError(message)


def sha(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, obj):
    with Path(path).open('x') as stream:
        stream.write(json.dumps(obj, indent=2, sort_keys=True) + '\n')


def git(root, *args):
    return subprocess.check_output(['git', '-C', str(root), *args], text=True).strip()


def relative(root, key):
    p = Path(key)
    need(not p.is_absolute() and '..' not in p.parts, f'Unsafe stage-relative key: {key}')
    return root / p


def check(mapping, root=None):
    need(bool(mapping), 'Empty pin set')
    for key, expected in mapping.items():
        path = relative(root, key) if root is not None else Path(key)
        need(path.is_file() and sha(path) == expected, f'Pin mismatch: {path}')


def inventory(root):
    rows = {}
    for p in sorted(root.rglob('*')):
        need(not p.is_symlink(), f'Snapshot may not contain symlinks: {p}')
        if p.is_file():
            rows[str(p.relative_to(root))] = sha(p)
    need(rows, f'Empty input directory: {root}')
    return rows


def descriptor(spec, name):
    item = spec[name]; path = Path(item['path']).resolve()
    need(sha(path) == item['sha256'], f'{name} receipt bytes differ')
    return path, read(path)


def collect(mapping, pins, root=None):
    need(bool(pins), 'Empty provenance pin set')
    for key, value in pins.items():
        # Official PGO qualification deliberately has both absolute external
        # keys and source-root-relative keys. Do not discard external pins.
        p = Path(key)
        if not p.is_absolute():
            need(root is not None and '..' not in p.parts, f'Unrooted provenance key: {key}')
            p = root / p
        p = p.resolve()
        need(p.is_file() and sha(p) == value, f'Provenance drift: {p}')
        need(str(p) not in mapping or mapping[str(p)] == value, f'Conflicting pin: {p}')
        mapping[str(p)] = value


def normal(value, label):
    need(type(value.get('exit_code')) is int and value['exit_code'] == 0
         and value.get('normal_exit', True) is True, f'{label} needs actual normal exit0')


def libraries(binary):
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('LD_', 'MTG_', 'PGO_')) and k != 'GLIBC_TUNABLES'}
    text = subprocess.check_output(['ldd', str(binary)], text=True, env=env)
    need('not found' not in text, f'Unresolved libraries: {binary}')
    rows = {}
    for line in text.splitlines():
        match = re.match(r'\s*(\S+) => (/\S+) \(', line)
        direct = re.match(r'\s*(/\S+) \(', line)
        if match:
            rows[match[1]] = str(Path(match[2]).resolve())
        elif direct:
            rows[Path(direct[1]).name] = str(Path(direct[1]).resolve())
    header = subprocess.check_output(['readelf', '-l', str(binary)], text=True)
    match = re.search(r'Requesting program interpreter: ([^\]]+)\]', header)
    need(match and rows, 'Expected Linux dynamic ELF with explicit interpreter')
    loader = str(Path(match[1]).resolve())
    rows[Path(match[1]).name] = loader
    need(all(Path(name).name == name for name in rows), 'Unsafe library soname')
    # DT_RPATH can precede --library-path. Refuse an ambiguous closure rather
    # than rewriting the byte-identical qualified ELF or relying on host paths.
    for path in {str(binary), *rows.values()}:
        dynamic = subprocess.check_output(['readelf', '-d', path], text=True)
        need(not re.search(r'\((?:RPATH|RUNPATH)\)', dynamic),
             f'ELF search path needs a separately reviewed loader closure: {path}')
    return dict(ldd=text, interpreter=loader, loader_name=Path(match[1]).name, paths=rows,
                pins={p: sha(p) for p in set(rows.values())})


def stage(spec_path, dest):
    spec_path = spec_path.resolve(); dest = dest.absolute()
    need(not dest.exists() and not dest.is_symlink(), 'Choose a NEW destination; no overwrite/resume')
    need(dest.parent.exists(), 'Destination parent must already exist')
    dest = dest.resolve()
    spec = read(spec_path); root = Path(spec['source_root']).resolve()
    need(spec['approved_by'] == '/root' and spec['approval_scope'] == 'SELECTED_QUALITY_INPUT_STAGING_ONLY',
         'Explicit ROOT exact-input selection is required')
    need(spec['profile_is_final'] is False, 'This recipe uses the ORIGINAL provisional common profile')
    need(git(root, 'rev-parse', 'HEAD:src') == spec['source_tree']
         and git(root, 'rev-parse', 'HEAD:test') == spec['test_tree'], 'Selected source/test differ')
    need(not git(root, 'status', '--porcelain', '--untracked-files=no'), 'Selected tracked checkout must be clean')
    declared = set(re.findall(r'"(MTG_CANTRIPS_[A-Z0-9_]+)"', (root / 'src/ai/HeuristicArm.h').read_text()))
    need(declared == set(FLAGS) == set(spec['candidate_flags'])
         and all(type(v) is bool for v in spec['candidate_flags'].values()),
         'This unchanged recipe supports exactly the four current prunes; revise explicitly for new levers')
    origin = {str(spec_path): sha(spec_path), str(Path(__file__).resolve()): sha(Path(__file__).resolve())}
    pp, pgo = descriptor(spec, 'pgo_qualification')
    fp, func = descriptor(spec, 'functional_qualification')
    fb, fbuild = descriptor(spec, 'functional_build_inputs')
    pn, pnormal = descriptor(spec, 'pgo_launcher_exit')
    fn, fnormal = descriptor(spec, 'functional_launcher_exit')
    bp, baseline = descriptor(spec, 'baseline_profile_receipt')
    cp, cost = descriptor(spec, 'early_play_cost_qualification')
    cn, cnormal = descriptor(spec, 'early_play_launcher_exit')
    for p in (pp, fp, fb, pn, fn, bp, cp, cn): origin[str(p)] = sha(p)
    need(pgo['status'] == PGO_STATUS and pgo['normal_rc'] == 0
         and pgo['source_tree'] == func['source_tree'] == spec['source_tree']
         and pgo['test_tree'] == func['test_tree'] == spec['test_tree'], 'Exact selected-source PGO/current tests required')
    need(set(spec['pgo_training_flags']) == set(FLAGS)
         and all(type(v) is bool for v in spec['pgo_training_flags'].values())
         and pgo['candidate_flags'] == spec['pgo_training_flags'], 'PGO flags differ from reviewed compiler-training flags')
    normal(pnormal, 'PGO launcher'); normal(fnormal, 'Functional launcher'); normal(cnormal, 'Early PLAY launcher')
    need(sha(pn) == pgo['launcher_exit_sha256']
         and pnormal['pre_training_sha256'] == pgo['input_receipt_sha256'], 'PGO actual exit belongs to another stage')
    need(func['status'] == 'FRESH_FUNCTIONAL_QUALIFICATION_PASS' and func['all_checks_passed'] is True
         and func['mode'] == 'private' and func['full_convergence'] is False, 'Current private functional green required')
    need(fbuild['source_tree'] == spec['source_tree'] and fbuild['test_tree'] == spec['test_tree']
         and fbuild['head'] == func['head'], 'Functional build provenance belongs to another source/test')
    collect(origin, fbuild.get('runtime_pins', fbuild.get('source_pins', {})), root)
    checks = func['checks']; names = [r['name'] for r in checks]
    need(len(names) == len(set(names)) and set(names) == set(spec['functional_logs'])
         and len(names) >= 10 and {'reg-default', 'ring', 'cantrips-default', 'cantrips-all-four',
         'full-baseline', 'full-default', 'full-all-four', 'human-restoration', 'unpruned-restoration'} <= set(names),
         'Every current functional check log and all required qualification modes must be pinned')
    for row in checks:
        need(row['normal_rc'] == 0 and row['expected_result_observed'] is True, 'A functional check failed')
        for counts in row['counts'].values():
            need(counts['failed'] == 0 and counts['passed'] == counts['total'] > 0, 'Incomplete functional counts')
        path = Path(spec['functional_logs'][row['name']]).resolve()
        collect(origin, {str(path): row['log_sha256']})
    bd = Path(spec['functional_binary_dir']).resolve()
    collect(origin, {str(bd / k): v for k, v in func['binary_pins'].items()})
    qdriver = Path(spec['functional_driver']).resolve()
    collect(origin, {str(qdriver): func['qualification_driver_sha256']})
    collect(origin, pgo['pins'], root)
    collect(origin, spec['input_pins'])
    need(bp == BASELINE / 'receipt.json' and baseline['status'] == 'BASELINE_PROFILE_STAGE_ONLY', 'Original baseline receipt required')
    collect(origin, baseline['pins'], BASELINE)
    common = BASELINE / 'decks/Cantrips'
    need(sha(common / 'Cantrips.cod') == sha(root / 'decks/Cantrips/Cantrips.cod'), 'Baseline profile/list pairing differs')
    # No training directory is eligible for the quality profile.
    profile_sha = baseline['pins']['decks/Cantrips/Cantrips.profile.json']
    need(profile_sha == sha(common / 'Cantrips.profile.json'), 'Use byte-identical ORIGINAL baseline profile')
    for rel in git(root, 'ls-files', 'src', 'test', 'scripts', 'cmake').splitlines():
        need(rel in pgo['pins'] and pgo['pins'][rel] == sha(root / rel), f'PGO missing current tracked source/test/script pin: {rel}')
    for rel in ('build.sh', 'CMakeLists.txt', 'CMakePresets.json', 'scripts/build_pgo.sh',
                'src/cards/data/cards.json', 'src/ai/data/heuristic_defaults.env', 'decks/Cantrips/Cantrips.cod'):
        need(pgo['pins'][rel] == sha(root / rel), f'PGO missing/stale runtime or build pin: {rel}')
    need((root / 'build/PGO/SRC_TREE').read_text().strip() == spec['source_tree'], 'Stale PGO stamp')
    # Accept the actual early comparator output contract, never GEN training ratios.
    costdir = Path(spec['early_play_stage']).resolve(); cs = read(costdir / 'STAGED.json')
    need(cp == costdir / 'comparison.json' and cost['status'] == 'PRELIMINARY_ACTUAL_SEARCHED_PLAY_COST'
         and cost['metric'] == 'searched_depth_budget_pooled_seeds_v2'
         and cost['source_tree'] == cs['source_tree'] == spec['source_tree']
         and cost['test_tree'] == cs['test_tree'] == spec['test_tree']
         and cost['profile_is_final'] is cs['profile_is_final'] is False
         and cost['one_pooled_run'] is True and cost['multiple'] == 3.0
         and cost['within_three_times'] is True
         and cost['preliminary_decision'] == 'WITHIN_RANGE_CONTINUE_QUALITY', 'Actual passed early PLAY gate required')
    ratio = cost['candidate_over_hinata']
    need(type(ratio) in (int, float) and math.isfinite(ratio) and 0 < ratio <= 3, 'PLAY ratio must be finite and <=3')
    need(cs['candidate_flags'] == spec['candidate_flags'], 'Early cost tested another selected policy')
    need(cs['pins']['decks/Cantrips/Cantrips.profile.json'] == profile_sha
         and cs['pins']['decks/Cantrips/Cantrips.cod'] == sha(root / 'decks/Cantrips/Cantrips.cod'), 'Early cost used different Cantrips apparatus')
    for rel in ('src/cards/data/cards.json', 'src/ai/data/heuristic_defaults.env'):
        need(cs['pins'][rel] == sha(root / rel), 'Early cost used different runtime inputs')
    need(cost['same_binary_sha256'] == cs['binary_sha256'] == pgo['pins']['build/PGO/mtg'], 'Early PLAY binary differs')
    need(cost['stage_sha256'] == cnormal['stage_sha256'] == sha(costdir / 'STAGED.json')
         and cost['launcher_exit_sha256'] == sha(cn), 'Early PLAY actual stage/launcher differs')
    need(len(cost['physical_outcomes']) == 1700 and len(cost['jobs']) == 8
         and sum(v['played'] for v in cost['jobs'].values()) == 1700, 'Full actual early PLAY cohort required')
    physical = cost['physical_outcomes']
    need(len({(r['job'], r['game_index']) for r in physical}) == 1700
         and sum(r['deck'].startswith('cantrips') for r in physical) == 1250
         and sum(r['deck'].startswith('hinata') for r in physical) == 450, 'Early PLAY physical identities/counts differ')
    cand = cost['decks']['cantrips']['cost_per_game_ms']; ref = cost['decks']['hinata']['cost_per_game_ms']
    need(cand > 0 and ref > 0 and cand <= 3 * ref and math.isclose(ratio, cand / ref, rel_tol=1e-12),
         'Early PLAY ratio disagrees with actual comparator deck costs')
    collect(origin, cost['final_pins'], costdir)
    collect(origin, cs['pins'], costdir); collect(origin, cs['origin_pins'])
    for folder, expected in cs['apparatus_files'].items():
        need(inventory(costdir / 'decks' / folder) == expected, 'Early PLAY apparatus siblings changed')
    for folder, expected in cs['input_directory_files'].items():
        need(inventory(costdir / folder) == expected, 'Early PLAY input inventory changed')
    for name in ('ENGINE_EXIT.json', 'RUNNER_COMPLETE.json'):
        value = read(costdir / name); normal(value, 'Early PLAY ' + name)
    need(read(costdir / 'ENGINE_EXIT.json')['normal_exit'] is True, 'Early engine was signalled')
    collect(origin, read(costdir / 'RUNNER_COMPLETE.json')['output_pins'], costdir)
    for rel in ('prepare-prune-quality.py', 'provisional-suite-entry.json'):
        path = OUTC / rel
        need(spec['recipe_pins'][str(path)] == sha(path), f'Unreviewed existing quality recipe: {rel}')
    need(set(spec['recipe_pins']) == {str(OUTC / n) for n in ('prepare-prune-quality.py', 'provisional-suite-entry.json')}, 'Pin both unchanged recipe files')
    collect(origin, spec['recipe_pins'])
    matrix = read(OUTC / 'provisional-suite-entry.json')
    need(matrix['tiers']['regression']['games'] == 2250 and len(matrix['tiers']['regression']['rows']) == 5
         and matrix['tiers']['overnight']['games'] == 11200 and len(matrix['tiers']['overnight']['rows']) == 16,
         'Full existing quality geometry changed')
    runtime = {name: libraries(root / 'build/PGO' / name) for name in ('mtg', 'mtg-analyze')}
    for name, libs in runtime.items():
        need(libs['pins'] == pgo['libraries'][name]['pins'], 'Runtime library resolution differs from qualified PGO')
        if spec['jemalloc_required']:
            need(any('jemalloc' in p for p in libs['pins']), 'Qualified jemalloc missing')
        collect(origin, libs['pins'])
    # Resolve and verify everything BEFORE creating the new stage. Failed stages
    # are retained; a later attempt always needs a new destination.
    check(origin)
    dest.mkdir()
    def copy(src, rel):
        target = relative(dest, rel); target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, target); need(sha(src) == sha(target), f'Snapshot copy mismatch: {src}')
    for rel in ('src/cards/data/cards.json', 'src/ai/data/heuristic_defaults.env', 'decks/Cantrips/Cantrips.cod'):
        copy(root / rel, rel)
    copy(common / 'Cantrips.profile.json', 'decks/Cantrips/Cantrips.profile.json')
    for name in runtime:
        copy(root / 'build/PGO' / name, 'bin/' + name)
    libnames = {}
    for libs in runtime.values():
        for name, path in libs['paths'].items():
            need(name not in libnames or libnames[name] == sha(path), 'Conflicting runtime soname')
            if name not in libnames: copy(Path(path), 'lib/' + name)
            libnames[name] = sha(path)
    for p, rel in ((pp, 'qualified-pgo.json'), (fp, 'qualified-functional.json'),
                   (fb, 'functional-build-inputs.json'),
                   (pn, 'pgo-launcher-exit.json'), (fn, 'functional-launcher-exit.json'),
                   (bp, 'baseline-profile-receipt.json'), (cp, 'early-play-comparison.json'),
                   (cn, 'early-play-launcher-exit.json'), (spec_path, 'input.json')):
        copy(p, 'receipts/' + rel)
    copy(OUTC / 'prepare-prune-quality.py', 'recipe/prepare-prune-quality.py')
    copy(OUTC / 'provisional-suite-entry.json', 'recipe/provisional-suite-entry.json')
    copy(Path(__file__).resolve(), 'driver.py')
    # Every verified original source/test/script/library/provenance pin has its
    # own immutable content blob. Deduplicate identical bytes without hardlinks.
    blobmap = {}
    for path, digest in sorted(origin.items()):
        rel = 'provenance/blobs/' + digest
        if not (dest / rel).exists(): copy(Path(path), rel)
        blobmap[path] = dict(sha256=digest, snapshot=rel)
    write(dest / 'provenance/index.json', blobmap)
    write(dest / 'runtime.json', dict(libraries=runtime,
          command_prefix={name: [str(dest / 'lib' / libs['loader_name']), '--inhibit-cache',
                            '--library-path', str(dest / 'lib'), str(dest / 'bin' / name)]
                          for name, libs in runtime.items()},
          requirement='Use this explicit staged loader command prefix, sanitized LD_/MTG_/PGO_/GLIBC_TUNABLES environment; verify before and after each phase.'))
    st = dict(status='STAGED_NOT_STARTED', created_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
              source_tree=spec['source_tree'], test_tree=spec['test_tree'], source_commit=git(root, 'rev-parse', 'HEAD'),
              profile_is_final=False, baseline_profile_source=baseline['source_tree'],
              candidate_flags=spec['candidate_flags'], pgo_training_flags=spec['pgo_training_flags'],
              binary_sha256=pgo['pins']['build/PGO/mtg'],
              original_profile_sha256=profile_sha, early_play_ratio=ratio, early_play_gate_passed=True,
              input_directories={name: inventory(dest / name) for name in ('bin', 'lib', 'src', 'decks', 'receipts', 'recipe', 'provenance')},
              origin_pins=origin, pins=inventory(dest), all_checks_passed=False, overall_certificate=False,
              scope=SCOPE, recipe_geometry=dict(training_arms=5, training_per_arm=2250, training_outcomes=11250,
              heldout_arms=2, heldout_per_arm=11200, heldout_outcomes=22400),
              launcher_requirements=['ROOT independently reviews exact stage and still-applicable early cost selection.',
              'Fresh nproc, exhaustive load/RAM audit, both next-big and tail-next-big locks; new explicit measured-tail approval if applicable.',
              'One pooled process per phase, full counts, sanitized env, explicit staged ELF loader/runtime.json command prefix.',
              'Verified active owner25min timer, acknowledged same-type backup, PID completion waiter, separate recurring2h status timer.',
              'Actual engine/runner/launcher normal0 plus final stage pins before comparison; every changed/searched-slower game diagnosis and actual d8b0 recovery; per-deck aggregate<=0.',
              'Python cannot verify host conversation cells or continuation after ended turns; ROOT must keep active and advance dependent stages.'])
    check(origin)
    need(git(root, 'rev-parse', 'HEAD:src') == spec['source_tree']
         and git(root, 'rev-parse', 'HEAD:test') == spec['test_tree']
         and not git(root, 'status', '--porcelain', '--untracked-files=no'),
         'Selected checkout changed while snapshotting')
    write(dest / 'STAGED.json', st)
    for p in dest.rglob('*'):
        if p.is_file(): p.chmod(0o555 if p.parent == dest / 'bin' or p.parent == dest / 'lib' else 0o444)
    # Root remains writable for the separately prepared quality manifests/logs.
    for p in sorted((p for p in dest.rglob('*') if p.is_dir()), reverse=True): p.chmod(0o555)
    verify(dest)
    print(json.dumps({k: v for k, v in st.items() if k not in ('pins', 'origin_pins', 'input_directories')}, indent=2))


def verify(dest):
    st = read(dest / 'STAGED.json'); check(st['pins'], dest)
    for folder, expected in st['input_directories'].items():
        need(inventory(dest / folder) == expected, f'Staged immutable input directory changed: {folder}')
    need(sha(Path(__file__).resolve()) == st['pins']['driver.py'], 'Use this stage\'s pinned driver')
    need(sha(dest / 'bin/mtg') == st['binary_sha256'], 'Exact ELF bytes changed')
    for row in read(dest / 'provenance/index.json').values():
        need(sha(relative(dest, row['snapshot'])) == row['sha256'], 'Archived provenance changed')
    return st


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest='command', required=True)
    s = sub.add_parser('stage'); s.add_argument('input', type=Path); s.add_argument('destination', type=Path)
    v = sub.add_parser('verify'); v.add_argument('stage', type=Path)
    a = parser.parse_args()
    if a.command == 'stage': stage(a.input, a.destination)
    else:
        verify(a.stage.resolve()); print('IMMUTABLE_QUALITY_INPUTS_VERIFIED; NO RUNTIME CERTIFICATE')


if __name__ == '__main__': main()
