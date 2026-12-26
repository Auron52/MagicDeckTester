"""Read-only full-cohort equivalence after both actual strict cost qualifiers pass."""
from pathlib import Path
import datetime
import hashlib
import json
import sys


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text())


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def cohort(stage, qualifier_exit, source, test):
    require(read(qualifier_exit)['exit_code'] == 0, 'Actual strict qualifier must exit0')
    report_path = stage / 'comparison.json'
    report = read(report_path)
    require(report['status'] == 'PRELIMINARY_ACTUAL_SEARCHED_PLAY_COST', 'Wrong report')
    require(report['source_tree'] == source and report['test_tree'] == test, 'Wrong source/test')
    require(report['stage_sha256'] == sha(stage / 'STAGED.json'), 'Wrong stage')
    require(report['launcher_exit_sha256'] == sha(stage / 'launcher-exit.json'), 'Wrong launcher')
    require(read(stage / 'launcher-exit.json')['exit_code'] == 0, 'Actual launcher must exit0')
    require(report['metric'] == 'searched_depth_budget_pooled_seeds_v2', 'Wrong cost metric')
    require(report['one_pooled_run'] is True and report['profile_is_final'] is False,
            'Wrong apparatus')
    for relative, expected in report['final_pins'].items():
        require(sha(stage / relative) == expected, 'Changed completed output: ' + relative)
    outcomes = report['physical_outcomes']
    require(len(outcomes) == 1700, 'Require complete unchanged1700 cohort')
    indexed = {}
    for outcome in outcomes:
        key = (outcome['job'], outcome['game_index'], outcome['physical_seed'])
        require(key not in indexed, 'Duplicate physical identity')
        indexed[key] = outcome
    require(len({key[0] for key in indexed}) == 8, 'Require all eight jobs')
    return indexed, report, {
        'stage': str(stage), 'comparison_sha256': sha(report_path),
        'actual_qualifier_exit': str(qualifier_exit),
        'actual_qualifier_exit_sha256': sha(qualifier_exit),
        'source_tree': source, 'test_tree': test,
    }


def main():
    require(len(sys.argv) == 6,
            'Usage: script OLD_STAGE NEW_STAGE OLD_QUALIFIER_EXIT NEW_QUALIFIER_EXIT NEW_OUTPUT')
    old_stage, new_stage, old_exit, new_exit, output = map(lambda p: Path(p).resolve(), sys.argv[1:])
    old, old_report, old_input = cohort(old_stage, old_exit,
        '4dd8bf680fc7fc145c44fbc91a11b02444cf7944',
        'e7b70effe5e71d21a5e631d2f7bded71c1d54d34')
    new, new_report, new_input = cohort(new_stage, new_exit,
        'b4549e20006f32cae7b3761d8cab79f10a596aa9',
        '26fbc49ab9331b418c210d96baacf512ccf4b318')
    require(set(old) == set(new), 'Physical cohorts differ')
    require(old_report['workers'] == new_report['workers'], 'Worker geometry differs')
    require(old_report['jobs'].keys() == new_report['jobs'].keys(), 'Job geometry differs')
    mismatches = []
    matched = {field: 0 for field in ('deck', 'turn', 'digest', 'units')}
    for key in sorted(old):
        changed = [field for field in matched if old[key][field] != new[key][field]]
        for field in matched:
            matched[field] += field not in changed
        if changed:
            mismatches.append({'identity': key, 'changed_fields': changed,
                               'before': old[key], 'after': new[key]})
    result = {
        'status': 'FULL1700_COPY_ONLY_EQUIVALENT' if not mismatches else 'FULL1700_MISMATCH_RETAINED',
        'utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'inputs': [old_input, new_input], 'comparator_sha256': sha(Path(__file__).resolve()),
        'outcomes': len(old), 'matched_by_field': matched, 'mismatches': mismatches,
        'scope': 'Read-only reuse of two normally qualified actual cost cohorts; no new engine run. '
                 'Matches establish these observed outcomes/digests/work, not universal equivalence '
                 'or quality/adoption/full-convergence certification.',
        'overall_certificate': False,
    }
    with output.open('x') as stream:
        stream.write(json.dumps(result, indent=2) + '\n')
    print(json.dumps({k: v for k, v in result.items() if k != 'mismatches'}, indent=2))
    return 0 if not mismatches else 1


if __name__ == '__main__':
    raise SystemExit(main())
