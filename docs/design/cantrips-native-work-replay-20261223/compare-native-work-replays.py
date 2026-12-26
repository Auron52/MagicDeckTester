#!/usr/bin/env python3
"""Compare four normally qualified native replays without erasing any delta."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def read(path):
    return json.loads(Path(path).read_text())


def differences(left, right):
    require(set(left) == set(right), 'Replay identities differ')
    result = []
    for key in sorted(left):
        changed = [field for field in ('turn', 'digest', 'units') if left[key][field] != right[key][field]]
        if changed:
            result.append(dict(identity=list(key), changed_fields=changed,
                               before=left[key], after=right[key]))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--replay', nargs=2, action='append', required=True,
                        metavar=('STAGE', 'ACTUAL_QUALIFIER_EXIT'))
    args = parser.parse_args()
    require(len(args.replay) == 4, 'Require exactly old0/new0/old1/new1 completed processes')
    arms, inputs, mismatch_reports, contexts = {}, [], set(), {}
    for stage_name, exit_name in args.replay:
        stage, actual_exit = Path(stage_name).resolve(), Path(exit_name).resolve()
        require(read(actual_exit)['exit_code'] == 0, 'Require actual qualifier normal0')
        report_path = stage / 'qualified.json'
        report, st = read(report_path), read(stage / 'STAGED.json')
        require(report['status'] == 'TWO_TARGET_NATIVE_REPLAY_NORMAL_COMPLETION_DIFFERENCES_RETAINED',
                'Require complete record qualification')
        require(report['stage_sha256'] == sha(stage / 'STAGED.json'), 'Wrong stage')
        require(report['source_tree'] == st['source_tree'] and report['test_tree'] == st['test_tree'],
                'Wrong source/test')
        for name, expected in report['final_pins'].items():
            require(sha(stage / name) == expected, 'Changed replay output: ' + name)
        require(sha(st['complete_mismatch_report']) == st['complete_mismatch_report_sha256'],
                'Changed full mismatch inventory')
        mismatch_reports.add(st['complete_mismatch_report_sha256'])
        identity = (st['arm'], st['replicate'])
        require(identity not in arms, 'Duplicate arm/replicate')
        outcomes = {(row['original_job'], row['game_index'], row['seed']): row
                    for row in report['physical_outcomes']}
        require(len(outcomes) == len(report['physical_outcomes']) == 2, 'Wrong replay identities')
        arms[identity] = outcomes
        runtime_pins = {name: value for name, value in st['pins'].items()
                        if name == 'manifest.json' or name.startswith(('bin/', 'src/', 'lib/', 'decks/'))}
        require(sha(stage / 'bin/mtg') == st['binary_sha256'], 'Wrong staged executable')
        cost = read(Path(st['cost_stage']) / 'comparison.json')
        require(sha(Path(st['cost_stage']) / 'comparison.json') == st['cost_comparison_sha256']
                and cost['source_tree'] == st['source_tree'] and cost['test_tree'] == st['test_tree']
                and cost['same_binary_sha256'] == st['binary_sha256'], 'Replay source/binary differs from its qualified cohort')
        full = read(st['complete_mismatch_report'])
        expected_input = full['inputs'][0 if st['arm'] == 'old' else 1]
        require(expected_input['stage'] == st['cost_stage']
                and expected_input['comparison_sha256'] == st['cost_comparison_sha256'], 'Wrong original arm')
        contexts[identity] = dict(source_tree=st['source_tree'], test_tree=st['test_tree'],
                                  binary_sha256=st['binary_sha256'], affinity_cpus=st['affinity_cpus'],
                                  runtime_input_pins=runtime_pins)
        inputs.append(dict(arm=st['arm'], replicate=st['replicate'], stage=str(stage),
                           qualified_sha256=sha(report_path), actual_qualifier_exit=str(actual_exit),
                           actual_qualifier_exit_sha256=sha(actual_exit),
                           source_tree=st['source_tree'], test_tree=st['test_tree'],
                           binary_sha256=st['binary_sha256']))
    require(set(arms) == {('old', 0), ('new', 0), ('old', 1), ('new', 1)} and len(mismatch_reports) == 1,
            'Wrong four-process comparison')
    for arm in ('old', 'new'):
        require(contexts[(arm, 0)] == contexts[(arm, 1)], 'Repeat source/binary/runtime inputs differ: ' + arm)
    def nonbinary(context):
        return {name: value for name, value in context['runtime_input_pins'].items() if not name.startswith('bin/')}
    require(nonbinary(contexts[('old', 0)]) == nonbinary(contexts[('new', 0)]),
            'Cross-arm runtime data/default/profile/library/manifest inputs differ')
    aa = {arm: differences(arms[(arm, 0)], arms[(arm, 1)]) for arm in ('old', 'new')}
    ab = {str(rep): differences(arms[('old', rep)], arms[('new', rep)]) for rep in (0, 1)}
    result = dict(status='AA_STABLE_NATIVE_DELTAS_RETAINED' if not any(aa.values())
                  else 'AA_INSTABILITY_RETAINED', utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  inputs=inputs, verified_contexts={f'{arm}{rep}': value for (arm, rep), value in contexts.items()},
                  within_arm_differences=aa, between_arm_differences=ab,
                  original_native32_deviations={f'{arm}{rep}': list(rows.values())
                                               for (arm, rep), rows in arms.items()},
                  comparator_sha256=sha(__file__),
                  scope='Two fresh-process targets only. Original native worker history is not reconstructed. '
                        'A/A stability and every A/B/native32 difference are retained; no causal explanation, '
                        'universal equivalence, cost, quality or adoption certificate.')
    with args.output.open('x') as stream:
        stream.write(json.dumps(result, indent=2, sort_keys=True) + '\n')
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0 if not any(aa.values()) else 1


if __name__ == '__main__':
    raise SystemExit(main())
