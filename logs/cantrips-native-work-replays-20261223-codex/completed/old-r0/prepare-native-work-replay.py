#!/usr/bin/env python3
"""Stage two explicit native-work targets only after both full cohorts qualify."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import shutil


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def write(path, value):
    with Path(path).open('x') as stream:
        stream.write(json.dumps(value, indent=2, sort_keys=True) + '\n')


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('equivalence', type=Path)
    parser.add_argument('equivalence_exit', type=Path)
    parser.add_argument('arm', choices=('old', 'new'))
    parser.add_argument('replicate', choices=('0', '1'))
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    equivalence = args.equivalence.resolve()
    eq = read(equivalence)
    require(eq['status'] == 'FULL1700_MISMATCH_RETAINED' and eq['outcomes'] == 1700,
            'Require completed fixed-cohort mismatch report')
    require(read(args.equivalence_exit)['exit_code'] == 1,
            'Require actual normal mismatch-comparator exit1')
    comparator = Path(__file__).resolve().parents[1] / 'cantrips-early-play-cost-20261222/compare-copy-only-cohorts.py'
    require(sha(comparator) == eq['comparator_sha256'], 'Comparator changed')
    module = load(comparator, 'cohort_comparator')
    cohorts = []
    for item in eq['inputs']:
        stage = Path(item['stage'])
        require(sha(stage / 'comparison.json') == item['comparison_sha256'], 'Comparison changed')
        qualifier = Path(item['actual_qualifier_exit'])
        require(sha(qualifier) == item['actual_qualifier_exit_sha256'], 'Qualifier receipt changed')
        indexed, report, verified = module.cohort(stage, qualifier, item['source_tree'], item['test_tree'])
        require(verified == item, 'Unverified full cohort identity')
        cohorts.append((stage, indexed, report))
    require(len(cohorts) == 2 and set(cohorts[0][1]) == set(cohorts[1][1]), 'Wrong cohorts')
    # Retain and recheck the ENTIRE mismatch inventory before selecting this bounded diagnostic.
    mismatches = []
    for identity in sorted(cohorts[0][1]):
        before, after = (item[1][identity] for item in cohorts)
        changed = [field for field in ('deck', 'turn', 'digest', 'units') if before[field] != after[field]]
        if changed:
            mismatches.append(dict(identity=list(identity), changed_fields=changed, before=before, after=after))
    require(mismatches == eq['mismatches'], 'Full mismatch inventory changed')
    index = 0 if args.arm == 'old' else 1
    cost, indexed, report = cohorts[index]
    st = read(cost / 'STAGED.json')
    originals = {job['name']: job for job in read(cost / 'manifest.json')['jobs']}
    selected, jobs = {}, []
    for gi, seed in ((62, 2064), (202, 2204)):
        key = ('cantrips_regression_d5_s2002', gi, seed)
        require(any(tuple(row['identity']) == key for row in mismatches), 'Reviewed target absent from complete mismatches')
        physical = indexed[key]
        name = 'native_work_gi' + str(gi)
        selected[name] = physical
        job = copy.deepcopy(originals[key[0]])
        require('depth' not in job and job['budget_ms'] == 20 and job['max_turns'] == 8,
                'Original depth/default/budget changed')
        require(len(job['flags']) == 4 and all(job['flags'].values()), 'Only current1111 policy')
        require(job['seed'] + gi == seed, 'Physical identity changed')
        job.update(name=name, seed=seed, game_index=gi, games=1, weight=0)
        jobs.append(job)
    dest = args.destination.resolve()
    require(not dest.exists(), 'Never overwrite a diagnostic stage')
    require(all(other not in dest.parents and dest not in other.parents for other, _, _ in cohorts),
            'Diagnostic stage must be separate from both cost stages')
    dest.mkdir(parents=True)
    for directory in ('bin', 'src', 'lib'):
        shutil.copytree(cost / directory, dest / directory)
    origins = {}
    for line in st['library_resolution']['ldd'].splitlines():
        if 'linux-vdso' in line:
            continue
        match = re.match(r'\s*(\S+) => (/\S+) \(', line)
        if match:
            name, origin = match.groups()
        else:
            match = re.match(r'\s*(/\S+) \(', line)
            require(match is not None, 'Unparsed dependency: ' + line)
            origin = match[1]
            name = Path(origin).name
        resolved = Path(origin).resolve()
        expected = st['library_resolution']['pins'].get(str(resolved))
        require(expected and sha(resolved) == expected, 'Qualified host dependency changed')
        target = dest / 'lib' / name
        if target.exists():
            require(sha(target) == expected, 'Bundled dependency changed')
        else:
            shutil.copy2(resolved, target)
        origins[str(target.relative_to(dest))] = dict(origin=str(resolved), sha256=expected)
    require({item['origin'] for item in origins.values()} == set(st['library_resolution']['pins']),
            'Incomplete pinned runtime closure')
    shutil.copytree(cost / 'decks/Cantrips', dest / 'decks/Cantrips')
    write(dest / 'manifest.json', dict(jobs=jobs))
    recipe = Path(__file__).resolve().parent
    for name in ('prepare-native-work-replay.py', 'run-native-work-replay.py', 'qualify-native-work-replay.py'):
        shutil.copy2(recipe / name, dest / name)
    pins = {str(path.relative_to(dest)): sha(path) for path in dest.rglob('*') if path.is_file()}
    for relative, expected in pins.items():
        if relative in origins:
            require(expected == origins[relative]['sha256'], 'Closure copy mismatch')
        elif relative != 'manifest.json' and not relative.endswith('-native-work-replay.py'):
            require(sha(cost / relative) == expected, 'Copied input changed: ' + relative)
    # Reverify the completed input after staging; this does not require current source stamps.
    module.cohort(cost, Path(eq['inputs'][index]['actual_qualifier_exit']), st['source_tree'], st['test_tree'])
    write(dest / 'STAGED.json', dict(
        status='NATIVE_WORK_REPLAY_PREPARED_NOT_RUN', arm=args.arm, replicate=int(args.replicate),
        source_tree=st['source_tree'], test_tree=st['test_tree'], binary_sha256=st['binary_sha256'],
        cost_stage=str(cost), cost_comparison_sha256=sha(cost / 'comparison.json'),
        cost_stage_sha256=sha(cost / 'STAGED.json'), affinity_cpus=32,
        complete_mismatch_report=str(equivalence), complete_mismatch_report_sha256=sha(equivalence),
        complete_mismatch_count=len(mismatches), selected_physical_games=selected,
        library_origins=origins, pins=pins,
        scope='Preparation only, no runtime/admission. Two fresh-process exact targets, renamed jobs; '
              'original native worker history is not reconstructed. Affinity32/actualworkers2/default caps. '
              'Every difference must be retained; no cost/quality/adoption certificate.'))
    print(json.dumps(dict(destination=str(dest), arm=args.arm, replicate=args.replicate,
                          selected=selected, complete_mismatch_count=len(mismatches)), indent=2))


if __name__ == '__main__':
    main()
