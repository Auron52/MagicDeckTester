#!/usr/bin/env python3
"""Verify focused slot-bound outcomes and the 34 gain-preservation rows."""

import gzip
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def rows(group):
    result = {}
    for path in (ROOT / group / 'wins').glob('*.wins'):
        seed, turn, digest = path.read_text().split()
        unit_seed, units = path.with_suffix('.units').read_text().split()
        assert seed == unit_seed
        name = path.stem.split('__', 1)[-1]
        result[name] = (int(seed), int(turn), digest, int(units))
    return result


def one(group, prefix):
    found = [value for name, value in rows(group).items() if name.startswith(prefix)]
    assert len(found) == 1, (group, prefix, len(found))
    return found[0]


def main():
    for group, commit in (
        ('unscanned', '69b47fd1c'), ('depthturn', '42f61037a'),
        ('depthturn3_gains', '42f61037a'), ('slotbound', '17ad75418'),
        ('slotbound_gains', '17ad75418'), ('trial34', '17ad75418')):
        meta = json.loads((ROOT / group / 'meta.json').read_text())
        assert meta['status'] == 'ENGINE_COMPLETE', group
        assert meta['source_tree'] == TREE if group in ('slotbound', 'slotbound_gains', 'trial34') else True
        assert meta['source_commit'].startswith(commit), group
        assert all(value == 0 for key, value in meta.items() if key.endswith('_exit')), group

    for arm, expected in (
        ('reserve0', (6, 3, 7, 6, 6)),
        ('slots0', (6, 3, 6, 6, 7)),
        ('slots4', (6, 3, 6, 6, 6)),
        ('slots5', (6, 3, 6, 6, 6)),
        ('slots6', (6, 3, 6, 6, 7)),
        ('slots4uncapped', (6, 3, 7, 6, 6))):
        group = 'slotbound/' + arm
        assert len(rows(group)) == 7
        actual = tuple(one(group, prefix)[1] for prefix in
                       ('Hydras', 'Goblins', 'BloodSun',
                        'StorageLands_alpha_bloom_c27',
                        'StorageLands_alpha_bloom_c47'))
        assert actual == expected, (group, actual, expected)
        assert one(group, 'EldraziDisplacerFlicker')[1:3] == (3, '95cce60d132babd5')
        assert one(group, 'Elves')[1:3] == (3, 'eeb1f059eee06ee1')
    assert one('slotbound/slots4', 'Hydras')[1:3] == (6, '912008e578e5db59')
    assert one('slotbound/slots4', 'Goblins')[1:3] == (3, '34b1c87e556b9bf2')
    assert one('slotbound/slots4', 'BloodSun')[1:3] == (6, '42fd91ddb226de5c')
    assert one('slotbound/slots4', 'StorageLands_alpha_bloom_c27')[1:3] == (6, '699575d473fd57ca')
    assert one('slotbound/slots4', 'StorageLands_alpha_bloom_c47')[1:3] == (6, 'cbf48f3bec04f8a2')
    assert one('unscanned/depth1max1', 'StorageLands_alpha_bloom_c47')[1] == 7
    assert one('depthturn/onlyturn3', 'Goblins')[1:3] == (3, '34b1c87e556b9bf2')
    assert one('depthturn/onlyturn1', 'Goblins')[1] == 4
    assert one('depthturn/onlyturn2', 'Goblins')[1] == 4

    a = rows('depthturn3_gains/baseline')
    b = rows('depthturn3_gains/candidate')
    assert len(a) == len(b) == 34 and set(a) == set(b)
    assert all(a[key][:3] == b[key][:3] for key in a)
    assert sum(value[3] for value in a.values()) == 283254
    assert sum(value[3] for value in b.values()) == 291095

    a = rows('slotbound_gains/baseline')
    b = rows('slotbound_gains/candidate')
    c = rows('trial34')
    assert len(a) == len(b) == len(c) == 34 and set(a) == set(b) == set(c)
    assert all(b[key][:3] == c[key][:3] for key in b)
    assert sum(value[3] for value in a.values()) == 283254
    assert sum(value[3] for value in b.values()) == 338669
    assert sum(value[3] for value in c.values()) == 332275
    fresh = json.loads((ROOT.parent / 'bp-wave-balanced-positive-fresh1542000-complete/result.json').read_text())
    gains = [row for row in fresh['changes'] if row['delta'] < 0]
    assert len(gains) == 34
    for row in gains:
        matched = [value for name, value in b.items()
                   if name.startswith(row['deck'] + '_alpha_bloom_c') and value[0] == row['seed']]
        assert len(matched) == 1, row
        assert matched[0][1:3] == (row['trial_wt'], row['trial_digest']), row

    exact = rows('exact_depth2')
    expected_exact = {1542056: 5, 1542070: 5, 1542268: 5, 1542291: 7,
                      1542699: 5, 1542778: 5, 1542828: 4, 1542271: 6,
                      1542473: 6, 1519243: 5, 1519309: 3, 1519700: 5}
    assert len(exact) == 12
    assert {value[0]: value[1] for value in exact.values()} == expected_exact
    assert json.loads((ROOT / 'exact_depth2/meta.json').read_text())['status'] == 'ENGINE_COMPLETE'
    exact_depth1 = rows('exact_depth1')
    assert len(exact_depth1) == 12
    assert {value[0]: value[1] for value in exact_depth1.values()} == expected_exact
    assert {value[0]: value[2] for value in exact_depth1.values()} == {
        value[0]: value[2] for value in exact.values()}
    assert json.loads((ROOT / 'exact_depth1/meta.json').read_text())['status'] == 'ENGINE_COMPLETE'
    changed = json.loads((ROOT / 'changed248/result.json').read_text())
    assert changed['status'] == 'COMPLETE' and changed['jobs'] == 248
    assert changed['new_later_vs_archived_a'] == changed['fd_reports'] == 0
    assert len(rows('changed248')) == 248
    depth1_changed = json.loads((ROOT / 'depth1_changed248/result.json').read_text())
    assert depth1_changed['status'] == 'COMPLETE' and depth1_changed['jobs'] == 248
    assert depth1_changed['new_later_vs_archived_a'] == depth1_changed['fd_reports'] == 0
    assert depth1_changed['earlier_vs_archived_original'] == 205
    assert depth1_changed['later_vs_archived_original'] == 38
    assert len(rows('depth1_changed248')) == 248
    assert any(row['name'] == 'candidate__Goblins_1526322' and row['candidate']['wt'] == 4
               for row in depth1_changed['later_original_rows'])

    assert one('soldiers_ablation/published_A', 'Soldiers')[1:3] == (4, '2830b429fb988ed5')
    assert one('soldiers_ablation/candidate', 'Soldiers')[1] == 5
    assert one('soldiers_ablation/no_depth2', 'Soldiers')[1:3] == (4, '2830b429fb988ed5')
    for arm in ('no_stream', 'no_reserve', 'no_slotbound', 'no_early_cap'):
        assert one('soldiers_ablation/' + arm, 'Soldiers')[1] == 5
    for prefix, turn, digest in (
        ('PreventDamage', 8, '1b5a76bbb7a5ab8c'),
        ('LandfallElementals', 4, '75edf8292db82b7a'),
        ('StompySurprise', 3, '9edea7db8a34229b'),
        ('UnpredictableCyclone', 5, '9636cd3ca5e3a312')):
        assert one('loss4_depth/depth1', prefix)[1:3] == (turn, digest)
        assert one('loss4_depth/depth2turn3', prefix)[1] > turn or one('loss4_depth/depth2turn3', prefix)[1] == -1

    focused = 'depth1_focused/depth1slots4'
    assert len(rows(focused)) == 7
    for prefix, turn, digest in (
        ('Hydras', 6, '912008e578e5db59'),
        ('BloodSun', 6, '42fd91ddb226de5c'),
        ('StorageLands_alpha_bloom_c27', 6, '699575d473fd57ca'),
        ('StorageLands_alpha_bloom_c47', 6, 'cbf48f3bec04f8a2'),
        ('Goblins', 4, '123984371a199488'),
        ('EldraziDisplacerFlicker', 3, '95cce60d132babd5'),
        ('Elves', 3, 'eeb1f059eee06ee1')):
        assert one(focused, prefix)[1:3] == (turn, digest)
    depth1_gains = rows('depth1_gains/candidate')
    assert len(depth1_gains) == 34
    assert sum(value[3] for value in depth1_gains.values()) == 332275
    for row in gains:
        matched = [value for name, value in depth1_gains.items()
                   if name.startswith(row['deck'] + '_alpha_bloom_c') and value[0] == row['seed']]
        assert len(matched) == 1 and matched[0][1:3] == (row['trial_wt'], row['trial_digest']), row
    assert len(rows('depth1_nostream_focused')) == 7
    assert one('depth1_nostream_focused', 'Hydras')[1] == 7
    assert one('depth1_nostream_focused', 'BloodSun')[1] == 6
    assert one('depth1_nostream_focused', 'StorageLands_alpha_bloom_c27')[1] == 6
    assert one('depth1_nostream_focused', 'StorageLands_alpha_bloom_c47')[1] == 6
    assert len(rows('depth1_tail3_focused')) == 8
    assert one('depth1_tail3_focused', 'Hydras')[1:3] == (6, '912008e578e5db59')
    assert one('depth1_tail3_focused', 'BloodSun')[1] == 7
    assert one('depth1_tail3_focused', 'Treefolk')[1:3] == (5, '661fe8d9420aef87')
    partial = json.loads((ROOT / 'depth1_partial_losses/result.json').read_text())
    assert len(partial) == 16 and all(row['matches_prior_a'] for row in partial)
    assert len(rows('depth1_partial_losses')) == 16
    all_losses = json.loads((ROOT / 'depth1_all_new_losses/result.json').read_text())
    assert len(all_losses) == 24
    assert sum(row['matches_prior_a'] for row in all_losses) == 23
    assert {(row['deck'], row['seed']) for row in all_losses if not row['matches_prior_a']} == {('Treefolk', 1541796)}
    assert len(rows('depth1_all_new_losses')) == 24
    treefolk = json.loads((ROOT / 'treefolk_ablation/result.json').read_text())
    assert treefolk['status'] == 'COMPLETE'
    assert treefolk['source_tree'] == TREE
    assert len(treefolk['rows']) == 7
    arm_rows = {row['arm']: row for row in treefolk['rows']}
    assert set(arm_rows) == {'depth1', 'a_schedule', 'no_stream', 'no_reserve',
                             'no_early_cap', 'no_slot_bound', 'no_unscanned_bound'}
    assert (arm_rows['a_schedule']['wt'], arm_rows['a_schedule']['digest']) == (5, '661fe8d9420aef87')
    assert (arm_rows['no_stream']['wt'], arm_rows['no_stream']['digest']) == (5, '661fe8d9420aef87')
    for arm in ('depth1', 'no_reserve', 'no_early_cap', 'no_slot_bound', 'no_unscanned_bound'):
        assert (arm_rows[arm]['wt'], arm_rows[arm]['digest']) == (6, '3f2b09dedfbb703d')
    trace_meta = json.loads((ROOT / 'treefolk_trace/result.json').read_text())
    assert trace_meta['status'] == 'COMPLETE' and trace_meta['source_tree'] == TREE
    stream_trace = json.loads((ROOT / 'treefolk_trace/stream/trace' /
                               trace_meta['arms']['stream']['trace_file']).read_text())
    base_trace = json.loads((ROOT / 'treefolk_trace/no_stream/trace' /
                             trace_meta['arms']['no_stream']['trace_file']).read_text())
    assert stream_trace['openingHand'] == base_trace['openingHand']
    assert stream_trace['turns'][:4] == base_trace['turns'][:4]
    assert stream_trace['turns'][4]['turn'] == base_trace['turns'][4]['turn'] == 2
    assert stream_trace['turns'][4]['phase'] == base_trace['turns'][4]['phase'] == 'MAIN_1'
    assert [x['cardName'] for x in stream_trace['turns'][4]['actions']] == ['Forest']
    assert [x['cardName'] for x in base_trace['turns'][4]['actions'] if 'cardName' in x] == [
        'Forest', 'Generous Ent', 'Treefolk Harbinger']
    assert stream_trace['result']['turn'] == 6 and base_trace['result']['turn'] == 5
    treefolk_exact = json.loads((ROOT / 'treefolk_exact/result.json').read_text())
    assert treefolk_exact['status'] == 'COMPLETE' and treefolk_exact['source_tree'] == TREE
    assert treefolk_exact['seed'] == 1541796 and treefolk_exact['win_turn'] == 5
    assert treefolk_exact['digest'] == '661fe8d9420aef87' and treefolk_exact['recovers']
    goblins_exact = json.loads((ROOT / 'goblins_exact/result.json').read_text())
    assert goblins_exact['status'] == 'COMPLETE' and goblins_exact['source_tree'] == TREE
    assert goblins_exact['seed'] == 1526322 and goblins_exact['win_turn'] == 3
    assert goblins_exact['digest'] == '34b1c87e556b9bf2' and goblins_exact['recovers']
    cyclone = json.loads((ROOT / 'cyclone_fresh/result.json').read_text())
    assert cyclone['status'] == 'COMPLETE' and cyclone['source_tree'] == TREE
    assert cyclone['expected_a'] == {'wt': 4, 'digest': '6ba72dd324d98d39'}
    assert [row['arm'] for row in cyclone['rows']] == [
        'depth1', 'no_stream', 'a_schedule', 'tail3', 'exact']
    for row in cyclone['rows']:
        raw = one(f"cyclone_fresh/{row['arm']}", 'UnpredictableCyclone_1542744')
        assert raw == (1542744, row['wt'], row['digest'], row['units'])
        assert (row['wt'], row['digest']) == ((5, 'd87cc2efaae67949') if row['arm'] == 'depth1'
                                             else (4, '6ba72dd324d98d39'))
    cyclone_trace = json.loads((ROOT / 'cyclone_trace/result.json').read_text())
    assert cyclone_trace['status'] == 'COMPLETE' and cyclone_trace['source_tree'] == TREE
    stream = json.loads((ROOT / 'cyclone_trace/depth1/trace' /
                         cyclone_trace['arms']['depth1']['trace_file']).read_text())
    no_stream = json.loads((ROOT / 'cyclone_trace/no_stream/trace' /
                            cyclone_trace['arms']['no_stream']['trace_file']).read_text())
    assert stream['openingHand'] == no_stream['openingHand']
    assert stream['turns'][0]['turn'] == no_stream['turns'][0]['turn'] == 1
    assert stream['turns'][0]['phase'] == no_stream['turns'][0]['phase'] == 'MAIN_1'
    assert stream['turns'][0]['actions'][2]['source'] == 'Ponder (shuffle)'
    assert no_stream['turns'][0]['actions'][2]['source'] == 'Ponder'
    assert stream['result']['turn'] == 5 and no_stream['result']['turn'] == 4
    for group, seed, turn, digest in (
        ('hydras_win_tag', 1541284, 6, '912008e578e5db59'),
        ('goblins_win_tag', 1526322, 3, '34b1c87e556b9bf2')):
        tag = json.loads((ROOT / group / 'result.json').read_text())
        assert tag['status'] == 'COMPLETE' and tag['source_tree'] == TREE
        assert (tag['win_turn'], tag['digest']) == (turn, digest)
        assert tag['fd_plan_tags'] and all('mana_added=0' in line for line in tag['fd_plan_tags'])
        assert ' bp=0@1 mana_added=0' in tag['fd_plan_tags'][-1]
        assert len(tag['bp_wave_probe']) == 1
        assert one(group, f"{group.split('_')[0].capitalize()}_{seed}")[:3] == (seed, turn, digest)
        raw_lines = gzip.open(ROOT / group / 'batch.err.gz', 'rt').read().splitlines()
        assert tag['fd_plan_tags'] == [line for line in raw_lines
                                        if line.startswith('[fd-plan] T') and 'mana_added=' in line]
        assert tag['bp_wave_probe'] == [line for line in raw_lines if line.startswith('[bp-waves]')]
    exact_root = ROOT / 'exact_gains34'
    exact_meta = json.loads((exact_root / 'meta.json').read_text())
    exact = json.loads((exact_root / 'result.json').read_text())
    exact_jobs = json.loads((exact_root / 'manifest.json').read_text())['jobs']
    digest = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    assert exact_meta['status'] == 'ENGINE_COMPLETE' and exact_meta['engine_exit'] == 0
    assert exact_meta['source_tree'] == exact['source_tree'] == TREE
    assert digest(exact_root / 'manifest.json') == exact_meta['manifest_sha256'] == exact['manifest_sha256']
    assert digest(ROOT / 'run-narrow-depth1-exact-gains34-launched.py') == exact_meta['runner_sha256']
    assert digest(ROOT / 'check-narrow-depth1-exact-gains34.py') == exact['checker_sha256']
    assert len(exact_jobs) == len(exact['rows']) == len(exact['job_checksums']) == 34
    original_exact = {}
    for group in ('non_alchemist', 'alchemist'):
        for path in (ROOT.parent / 'narrow-original-unlimited-fresh1542000-complete' / group / 'wins').glob('*.wins'):
            deck = path.stem.split('__', 1)[1].split('_alpha_bloom_c', 1)[0]
            seed, turn, original_digest = path.read_text().split()
            original_exact[(deck, int(seed))] = (int(turn), original_digest)
    assert len(original_exact) == 34
    for job, row in zip(exact_jobs, exact['rows']):
        name = job['name']
        assert (row['deck'], row['seed']) in original_exact
        assert job['seed'] == job['game_index'] == row['seed']
        assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile']
        win_path = exact_root / 'wins' / (name + '.wins')
        unit_path = exact_root / 'wins' / (name + '.units')
        assert exact['job_checksums'][name] == {'wins': digest(win_path), 'units': digest(unit_path)}
        seed, turn, exact_digest = win_path.read_text().split()
        unit_seed, units = unit_path.read_text().split()
        assert int(seed) == int(unit_seed) == row['seed']
        assert row['candidate_exact'] == {'wt': int(turn), 'digest': exact_digest, 'units': int(units)}
        assert (row['original_exact']['wt'], row['original_exact']['digest']) == original_exact[(row['deck'], row['seed'])]
    assert exact['candidate_keeps_play_turn'] == sum(
        0 < row['candidate_exact']['wt'] <= row['play_a_wt'] for row in exact['rows']) == 34
    assert exact['candidate_beats_original_exact'] == sum(
        row['candidate_exact']['wt'] < row['original_exact']['wt'] for row in exact['rows']) == 28
    fresh_root = ROOT / 'fresh_losses_exact'
    fresh_meta = json.loads((fresh_root / 'meta.json').read_text())
    fresh = json.loads((fresh_root / 'result.json').read_text())
    fresh_jobs = json.loads((fresh_root / 'manifest.json').read_text())['jobs']
    assert fresh_meta['status'] == 'ENGINE_COMPLETE' and fresh_meta['engine_exit'] == 0
    assert fresh_meta['source_tree'] == fresh['source_tree'] == TREE
    assert digest(fresh_root / 'manifest.json') == fresh_meta['manifest_sha256'] == fresh['manifest_sha256']
    assert digest(ROOT / 'run-narrow-depth1-fresh-losses-exact.py') == fresh_meta['runner_sha256'] == fresh['runner_sha256']
    assert [(job['seed'], job['depth'], job['budget_ms'], job['ignore_play_profile'])
            for job in fresh_jobs] == [(1542488, 8, 0, True), (1542066, 8, 0, True)]
    assert [(row['deck'], row['seed'], row['win_turn'], row['digest']) for row in fresh['rows']] == [
        ('Hydras', 1542488, 6, 'e39e5d4cc7d92317'),
        ('MazesEnd', 1542066, 5, '26c93e26d20d5cca')]
    for job, row in zip(fresh_jobs, fresh['rows']):
        name = job['name']
        seed, turn, win_digest = (fresh_root / 'wins' / (name + '.wins')).read_text().split()
        unit_seed, units = (fresh_root / 'wins' / (name + '.units')).read_text().split()
        assert int(seed) == int(unit_seed) == row['seed'] == job['seed']
        assert (int(turn), win_digest, int(units)) == (row['win_turn'], row['digest'], row['units'])
        assert row['recovers'] and row['win_turn'] <= row['expected_wt']
    observed_root = ROOT / 'observed_nested_focused'
    observed_meta = json.loads((observed_root / 'meta.json').read_text())
    observed = json.loads((observed_root / 'result.json').read_text())
    assert observed_meta['status'] == observed['status'] == 'COMPLETE'
    assert observed_meta['base_tree'] == observed['base_tree'] == TREE
    assert digest(observed_root / 'manifest.json') == observed_meta['manifest_sha256'] == observed['manifest_sha256']
    assert hashlib.sha256(gzip.decompress((observed_root / 'source.diff.gz').read_bytes())).hexdigest() == observed_meta['source_diff_sha256']
    assert digest(ROOT / 'run-narrow-observed-nested-focused.py') == observed_meta['runner_sha256'] == observed['runner_sha256']
    assert observed_meta['jobs'] == 9 and set(observed['arms']) == {'cadence', 'no_stream', 'observed'}
    for arm, details in observed['arms'].items():
        assert len(details['rows']) == 9
        raw = rows('observed_nested_focused/' + arm)
        assert len(raw) == 9
        for row in details['rows']:
            assert raw[row['name'].split('__', 1)[1]] == (row['seed'], row['wt'], row['digest'], row['units'])
    cadence = {r['name']: r for r in observed['arms']['cadence']['rows']}
    no_stream = {r['name']: r for r in observed['arms']['no_stream']['rows']}
    observed_rows = {r['name']: r for r in observed['arms']['observed']['rows']}
    assert set(cadence) == set(no_stream) == set(observed_rows)
    assert all((observed_rows[name]['wt'], observed_rows[name]['digest']) ==
               (no_stream[name]['wt'], no_stream[name]['digest']) for name in cadence)
    assert sum(observed_rows[name]['units'] != no_stream[name]['units'] for name in cadence) == 2
    assert next(row for row in observed_rows.values() if 'Hydras' in row['name'])['wt'] == 7
    assert next(row for row in observed_rows.values() if 'Goblins' in row['name'])['wt'] == 4
    hosted_root = ROOT / 'hosted_nested_focused'
    hosted_meta = json.loads((hosted_root / 'meta.json').read_text())
    hosted = json.loads((hosted_root / 'result.json').read_text())
    assert hosted_meta['status'] == hosted['status'] == 'COMPLETE'
    assert hosted_meta['base_tree'] == hosted['base_tree'] == TREE
    assert digest(hosted_root / 'manifest.json') == hosted_meta['manifest_sha256'] == hosted['manifest_sha256']
    assert hashlib.sha256(gzip.decompress((hosted_root / 'source.diff.gz').read_bytes())).hexdigest() == hosted_meta['source_diff_sha256']
    assert digest(ROOT / 'run-narrow-hosted-nested-focused.py') == hosted_meta['runner_sha256'] == hosted['runner_sha256']
    assert hosted_meta['jobs'] == 9 and set(hosted['arms']) == {'cadence', 'no_stream', 'hosted'}
    for arm, details in hosted['arms'].items():
        assert len(details['rows']) == 9
        raw = rows('hosted_nested_focused/' + arm)
        assert len(raw) == 9
        for row in details['rows']:
            assert raw[row['name'].split('__', 1)[1]] == (row['seed'], row['wt'], row['digest'], row['units'])
    hosted_off = {r['name']: r for r in hosted['arms']['no_stream']['rows']}
    hosted_rows = {r['name']: r for r in hosted['arms']['hosted']['rows']}
    assert set(hosted_off) == set(hosted_rows)
    assert all((hosted_rows[name]['wt'], hosted_rows[name]['digest']) ==
               (hosted_off[name]['wt'], hosted_off[name]['digest']) for name in hosted_off)
    assert sum(hosted_rows[name]['units'] != hosted_off[name]['units'] for name in hosted_off) == 2
    assert next(row for row in hosted_rows.values() if 'Hydras' in row['name'])['wt'] == 7
    assert next(row for row in hosted_rows.values() if 'Goblins' in row['name'])['wt'] == 4
    base_root = ROOT / 'base_observed_focused'
    base_meta = json.loads((base_root / 'meta.json').read_text())
    base = json.loads((base_root / 'result.json').read_text())
    assert base_meta['status'] == base['status'] == 'COMPLETE'
    assert base_meta['base_tree'] == base['base_tree'] == TREE
    assert digest(base_root / 'manifest.json') == base_meta['manifest_sha256'] == base['manifest_sha256']
    assert hashlib.sha256(gzip.decompress((base_root / 'source.diff.gz').read_bytes())).hexdigest() == base_meta['source_diff_sha256']
    assert digest(ROOT / 'run-narrow-base-observed-focused.py') == base_meta['runner_sha256'] == base['runner_sha256']
    assert base_meta['jobs'] == 9 and set(base['arms']) == {'cadence', 'no_stream', 'base_observed'}
    for arm, details in base['arms'].items():
        assert len(details['rows']) == 9
        raw = rows('base_observed_focused/' + arm)
        assert len(raw) == 9
        for row in details['rows']:
            assert raw[row['name'].split('__', 1)[1]] == (row['seed'], row['wt'], row['digest'], row['units'])
    base_off = {r['name']: r for r in base['arms']['no_stream']['rows']}
    base_rows = {r['name']: r for r in base['arms']['base_observed']['rows']}
    assert set(base_off) == set(base_rows)
    assert all((base_rows[name]['wt'], base_rows[name]['digest'], base_rows[name]['units']) ==
               (base_off[name]['wt'], base_off[name]['digest'], base_off[name]['units']) for name in base_off)
    shadow_root = ROOT / 'shadow_observed_focused'
    shadow_meta = json.loads((shadow_root / 'meta.json').read_text())
    shadow = json.loads((shadow_root / 'result.json').read_text())
    assert shadow_meta['status'] == shadow['status'] == 'COMPLETE'
    assert shadow_meta['base_tree'] == shadow['base_tree'] == TREE
    assert digest(shadow_root / 'manifest.json') == shadow_meta['manifest_sha256'] == shadow['manifest_sha256']
    assert hashlib.sha256(gzip.decompress((shadow_root / 'source.diff.gz').read_bytes())).hexdigest() == shadow_meta['source_diff_sha256']
    assert digest(ROOT / 'run-narrow-shadow-observed-focused.py') == shadow_meta['runner_sha256'] == shadow['runner_sha256']
    assert shadow_meta['jobs'] == 9 and set(shadow['arms']) == {'cadence', 'no_stream', 'shadow_observed'}
    for arm, details in shadow['arms'].items():
        assert len(details['rows']) == 9
        raw = rows('shadow_observed_focused/' + arm)
        assert len(raw) == 9
        for row in details['rows']:
            assert raw[row['name'].split('__', 1)[1]] == (row['seed'], row['wt'], row['digest'], row['units'])
    shadow_off = {r['name']: r for r in shadow['arms']['no_stream']['rows']}
    shadow_rows = {r['name']: r for r in shadow['arms']['shadow_observed']['rows']}
    assert set(shadow_off) == set(shadow_rows)
    assert all((shadow_rows[name]['wt'], shadow_rows[name]['digest']) ==
               (shadow_off[name]['wt'], shadow_off[name]['digest']) for name in shadow_off)
    assert sum(shadow_rows[name]['units'] != shadow_off[name]['units'] for name in shadow_off) == 1
    assert next(row for row in shadow_rows.values() if 'Hydras' in row['name'])['wt'] == 7
    trace_root = ROOT / 'hydras_rank_trace'
    trace_meta = json.loads((trace_root / 'meta.json').read_text())
    trace = json.loads((trace_root / 'result.json').read_text())
    assert trace_meta == trace and trace['status'] == 'COMPLETE' and trace['source_tree'] == TREE
    assert digest(trace_root / 'manifest.json') == trace['manifest_sha256']
    assert digest(ROOT / 'run-narrow-hydras-rank-trace.py') == trace['runner_sha256']
    assert set(trace['arms']) == {'cadence', 'no_stream'}
    prior_plans = {}
    for arm, detail in trace['arms'].items():
        arm_root = trace_root / arm
        raw_err = gzip.decompress((arm_root / 'batch.err.gz').read_bytes())
        lines = raw_err.decode().splitlines()
        assert hashlib.sha256(raw_err).hexdigest() == detail['batch_err_sha256']
        assert digest(arm_root / 'batch.out') == detail['batch_out_sha256']
        assert detail['wave_target'] == [line for line in lines
                                         if line.startswith('[fsw-wave]') and 'bp=0@1' in line]
        assert detail['root_scan_count'] == sum(line.startswith('[fs-root] scan') for line in lines)
        prior_plans[arm] = [line for line in lines if line.startswith('[fd-plan] T')
                            and any(f'T{turn} ' in line for turn in range(1, 6))]
        assert one('hydras_rank_trace/' + arm, 'Hydras') == (
            1541284, detail['win_turn'], detail['digest'], detail['units'])
    assert (trace['arms']['cadence']['win_turn'], trace['arms']['no_stream']['win_turn']) == (6, 7)
    assert len(prior_plans['cadence']) == 22 and prior_plans['cadence'] == prior_plans['no_stream']
    assert len(trace['arms']['cadence']['wave_target']) == 1
    assert 'kill=1' in trace['arms']['cadence']['wave_target'][0]
    assert trace['arms']['no_stream']['wave_target'] == []
    for group, runner in (('hydras_slot_origin', 'run-narrow-hydras-slot-origin.py'),
                          ('hydras_slot_type', 'run-narrow-hydras-slot-type.py')):
        slot_root = ROOT / group
        slot_meta = json.loads((slot_root / 'meta.json').read_text())
        slot = json.loads((slot_root / 'result.json').read_text())
        assert slot_meta == slot and slot['status'] == 'COMPLETE' and slot['source_tree'] == TREE
        assert digest(slot_root / 'manifest.json') == slot['manifest_sha256']
        assert digest(ROOT / runner) == slot['runner_sha256']
        assert hashlib.sha256(gzip.decompress((slot_root / 'source.diff.gz').read_bytes())).hexdigest() == slot['source_diff_sha256']
        assert set(slot['arms']) == {'cadence', 'no_stream'}
        for arm, detail in slot['arms'].items():
            arm_root = slot_root / arm
            err = gzip.decompress((arm_root / 'batch.err.gz').read_bytes())
            lines = err.decode().splitlines()
            assert hashlib.sha256(err).hexdigest() == detail['batch_err_sha256']
            assert digest(arm_root / 'batch.out') == detail['batch_out_sha256']
            assert detail['slot_origin'] == [line for line in lines if line.startswith('[slot-origin]')]
            if group == 'hydras_slot_type':
                assert detail['slot_handout'] == [line for line in lines if line.startswith('[slot-handout]')]
            assert one(group + '/' + arm, 'Hydras') == (
                1541284, detail['win_turn'], detail['digest'], detail['units'])
        assert (slot['arms']['cadence']['win_turn'], slot['arms']['no_stream']['win_turn']) == (6, 7)
        assert slot['arms']['cadence']['slot_origin'] == slot['arms']['no_stream']['slot_origin']
    type_result = json.loads((ROOT / 'hydras_slot_type/result.json').read_text())
    assert len(type_result['arms']['cadence']['slot_handout']) == 1
    assert 'compound=1' in type_result['arms']['cadence']['slot_handout'][0]
    assert 'at=1 pre=[7,]' in type_result['arms']['cadence']['slot_handout'][0]
    assert type_result['arms']['no_stream']['slot_handout'] == []
    compound_root = ROOT / 'compound_early_focused'
    compound_meta = json.loads((compound_root / 'meta.json').read_text())
    compound = json.loads((compound_root / 'result.json').read_text())
    assert compound_meta['status'] == compound['status'] == 'COMPLETE'
    assert compound_meta['base_tree'] == compound['base_tree'] == TREE
    assert digest(compound_root / 'manifest.json') == compound_meta['manifest_sha256'] == compound['manifest_sha256']
    assert hashlib.sha256(gzip.decompress((compound_root / 'source.diff.gz').read_bytes())).hexdigest() == compound_meta['source_diff_sha256']
    assert digest(ROOT / 'run-narrow-compound-early-focused.py') == compound_meta['runner_sha256'] == compound['runner_sha256']
    assert compound_meta['jobs'] == 9 and set(compound['arms']) == {'cadence', 'no_stream', 'compound_early'}
    for arm, detail in compound['arms'].items():
        raw = rows('compound_early_focused/' + arm)
        assert len(detail['rows']) == len(raw) == 9
        for row in detail['rows']:
            assert raw[row['name'].split('__', 1)[1]] == (row['seed'], row['wt'], row['digest'], row['units'])
    new_rows = {r['name']: r for r in compound['arms']['compound_early']['rows']}
    assert next(r for r in new_rows.values() if 'Hydras' in r['name'])['wt'] == 6
    assert next(r for r in new_rows.values() if 'Goblins' in r['name'])['wt'] == 4
    assert next(r for r in new_rows.values() if 'Treefolk' in r['name'])['wt'] == 5
    assert next(r for r in new_rows.values() if 'UnpredictableCyclone' in r['name'])['wt'] == 4
    assert [r['wt'] for r in new_rows.values() if 'StorageLands' in r['name']] == [6, 6]
    assert next(r for r in new_rows.values() if 'BloodSun' in r['name'])['wt'] == 6
    gain_root = ROOT / 'compound_early_gains34'
    gain_meta = json.loads((gain_root / 'meta.json').read_text())
    gain = json.loads((gain_root / 'result.json').read_text())
    assert gain_meta['status'] == 'ENGINE_COMPLETE' and gain_meta['compound_early_exit'] == 0
    assert gain['status'] == 'COMPLETE' and gain['source_commit'] == gain_meta['source_commit']
    assert gain['source_file_sha256'] == gain_meta['source_file_sha256'] == compound_meta['source_file_sha256']
    assert gain['binary_sha256'] == gain_meta['binary_sha256'] == compound_meta['binary_sha256']
    assert digest(ROOT / 'run-narrow-compound-early-gains34.py') == gain_meta['runner_sha256'] == gain['runner_sha256']
    assert digest(ROOT / 'check-narrow-compound-gains34.py') == gain['checker_sha256']
    assert digest(gain_root / 'compound_early/manifest.json') == gain['manifest_sha256']
    assert len(gain['rows']) == len(gain['job_checksums']) == 34
    assert gain['preserved_turns'] == gain['preserved_digests'] == 34 and gain['total_units'] == 332275
    gain_jobs = json.loads((gain_root / 'compound_early/manifest.json').read_text())['jobs']
    for job, row in zip(gain_jobs, gain['rows']):
        name = job['name']
        win = gain_root / 'compound_early/wins' / (name + '.wins')
        unit = gain_root / 'compound_early/wins' / (name + '.units')
        assert gain['job_checksums'][name] == {'wins': digest(win), 'units': digest(unit)}
        seed, turn, win_digest = win.read_text().split()
        unit_seed, units = unit.read_text().split()
        assert int(seed) == int(unit_seed) == row['seed'] == job['seed']
        assert (int(turn), win_digest, int(units)) == (row['win_turn'], row['digest'], row['units'])
        assert (row['win_turn'], row['digest']) == (row['a_win_turn'], row['a_digest'])
    for group, runner in (('maze_replay', 'run-narrow-compound-maze-replay.py'),
                          ('maze_trace', 'run-narrow-compound-maze-trace.py')):
        maze_root = ROOT / group
        maze = json.loads((maze_root / 'result.json').read_text())
        note = json.loads((maze_root / 'archive_manifest.json').read_text())
        assert maze['source_tree'] == 'a6e010fc72e54f5779d77366bf60b34cb5953c8c'
        assert maze['binary_sha256'] == '2c3cf036b13b84cc9b6454de3966d11a6bf47a4c9c8e70a2fb154ab6874ef689'
        assert digest(ROOT / runner) == note['runner_sha256']
        assert digest(maze_root / 'result.json') == note['result_sha256']
        assert digest(maze_root / 'manifest.json') == maze['manifest_sha256']
        for name, expected_sha in note['files'].items():
            assert digest(maze_root / name) == expected_sha
        for arm, expected in (('off', (5, '393fc7072cd37a15', 62531)),
                              ('on', (6, 'b0e705b7086934b9', 62501))):
            win = (maze_root / arm / 'wins/maze__1541424.wins').read_text().split()
            unit = (maze_root / arm / 'wins/maze__1541424.units').read_text().split()
            assert win[0] == unit[0] == '1541424'
            assert (int(win[1]), win[2], int(unit[1])) == expected
            assert (maze['arms'][arm]['wt'], maze['arms'][arm]['digest'],
                    maze['arms'][arm]['units']) == expected
            assert digest(maze_root / arm / 'batch.out') == maze['arms'][arm]['stdout_sha256']
            raw_err = gzip.decompress((maze_root / arm / 'batch.err.gz').read_bytes())
            assert hashlib.sha256(raw_err).hexdigest() == maze['arms'][arm]['stderr_sha256']
        if group == 'maze_trace':
            off = gzip.decompress((maze_root / 'off/batch.err.gz').read_bytes()).decode()
            on = gzip.decompress((maze_root / 'on/batch.err.gz').read_bytes()).decode()
            assert '[fd] T5 line win=5 searched_depth=1' in off
            assert '[fd] T5 line win=6 searched_depth=2' in on
    for group, runner in (('sidecar_refund_focused', 'run-narrow-compound-sidecar-focused.py'),
                          ('sidecar_isolated_focused', 'run-narrow-compound-sidecar-isolated-focused.py'),
                          ('compound_now_focused', 'run-narrow-compound-now-focused.py')):
        side_root = ROOT / group
        side = json.loads((side_root / 'result.json').read_text())
        meta = json.loads((side_root / 'meta.json').read_text())
        note = json.loads((side_root / 'archive_manifest.json').read_text())
        assert side['status'] == meta['status'] == 'COMPLETE'
        assert side['runner_sha256'] == meta['runner_sha256'] == note['runner_sha256'] == digest(ROOT / runner)
        assert side['binary_sha256'] == meta['binary_sha256']
        assert side['manifest_sha256'] == meta['manifest_sha256'] == digest(side_root / 'manifest.json')
        assert side['source_file_sha256'] == meta['source_file_sha256']
        assert meta['source_diff_sha256'] == digest(side_root / 'source.diff')
        assert set(side['arms']) == {'off', 'sidecar'} and meta['jobs'] == 10
        for name, expected_sha in note['files'].items():
            assert digest(side_root / name) == expected_sha
        for arm, detail in side['arms'].items():
            assert len(detail['rows']) == 10
            assert digest(side_root / arm / 'batch.out') == detail['batch_out_sha256']
            assert digest(side_root / arm / 'batch.err') == detail['batch_err_sha256']
            for row in detail['rows']:
                win = (side_root / arm / 'wins' / (row['name'] + '.wins')).read_text().split()
                unit = (side_root / arm / 'wins' / (row['name'] + '.units')).read_text().split()
                assert (int(win[0]), int(win[1]), win[2], int(unit[1])) == (
                    row['seed'], row['wt'], row['digest'], row['units'])
                assert unit[0] == win[0]
        rows_off = {r['name']: r for r in side['arms']['off']['rows']}
        rows_on = {r['name']: r for r in side['arms']['sidecar']['rows']}
        assert next(r for r in rows_off.values() if 'Hydras' in r['name'])['wt'] == 7
        assert next(r for r in rows_on.values() if 'Hydras' in r['name'])['wt'] == 6
        assert next(r for r in rows_off.values() if 'MazesEnd' in r['name'])['wt'] == 5
        assert next(r for r in rows_on.values() if 'MazesEnd' in r['name'])['wt'] == 6
    side_trace_root = ROOT / 'sidecar_maze_trace'
    side_trace = json.loads((side_trace_root / 'result.json').read_text())
    side_note = json.loads((side_trace_root / 'archive_manifest.json').read_text())
    assert digest(ROOT / 'run-narrow-sidecar-maze-trace.py') == side_note['runner_sha256']
    for name, expected_sha in side_note['files'].items():
        assert digest(side_trace_root / name) == expected_sha
    for arm, expected_turn in (('off', 5), ('on', 6)):
        raw = gzip.decompress((side_trace_root / arm / 'batch.err.gz').read_bytes())
        assert hashlib.sha256(raw).hexdigest() == side_trace['arms'][arm]['stderr_sha256']
        assert side_trace['arms'][arm]['wt'] == expected_turn
    assert '[fd] T5 line win=5 searched_depth=1' in gzip.decompress((side_trace_root / 'off/batch.err.gz').read_bytes()).decode()
    assert '[fd] T5 line win=6 searched_depth=2' in gzip.decompress((side_trace_root / 'on/batch.err.gz').read_bytes()).decode()
    now_trace_root = ROOT / 'compound_now_maze_fsw'
    now_trace = json.loads((now_trace_root / 'result.json').read_text())
    now_note = json.loads((now_trace_root / 'archive_manifest.json').read_text())
    assert digest(ROOT / 'run-narrow-compound-now-maze-fsw.py') == now_note['runner_sha256']
    for name, expected_sha in now_note['files'].items():
        assert digest(now_trace_root / name) == expected_sha
    now_lines = {}
    for arm, expected_turn in (('off', 5), ('on', 6)):
        raw = gzip.decompress((now_trace_root / arm / 'batch.err.gz').read_bytes())
        assert hashlib.sha256(raw).hexdigest() == now_trace['arms'][arm]['stderr_sha256']
        assert now_trace['arms'][arm]['wt'] == expected_turn
        now_lines[arm] = raw.decode().splitlines()
    winning_rank = 'p=land=Manor Gate; bp=10@1 after=20 kill=0 cont=[k4:Heap Gate,k0:Exploration,k4:The Black Gate,k0:Manabond,k30:Maze\'s End,k30:Maze\'s End,]'
    assert any(winning_rank in line for line in now_lines['off'])
    assert not any(winning_rank in line for line in now_lines['on'])
    isolated_root = ROOT / 'isolated_walker_focused'
    isolated = json.loads((isolated_root / 'result.json').read_text())
    isolated_meta = json.loads((isolated_root / 'meta.json').read_text())
    isolated_note = json.loads((isolated_root / 'archive_manifest.json').read_text())
    assert isolated['status'] == isolated_meta['status'] == 'COMPLETE'
    assert isolated['runner_sha256'] == isolated_note['runner_sha256'] == digest(ROOT / 'run-narrow-compound-isolated-walker-focused.py')
    assert isolated['source_file_sha256'] == isolated_meta['source_file_sha256']
    assert isolated_meta['source_diff_sha256'] == digest(isolated_root / 'source.diff')
    assert isolated['binary_sha256'] == isolated_meta['binary_sha256']
    assert isolated['manifest_sha256'] == digest(isolated_root / 'manifest.json')
    for name, expected_sha in isolated_note['files'].items():
        assert digest(isolated_root / name) == expected_sha
    off_rows = {r['name']: r for r in isolated['arms']['off']['rows']}
    on_rows = {r['name']: r for r in isolated['arms']['sidecar']['rows']}
    assert set(off_rows) == set(on_rows) and len(off_rows) == 10
    for arm, detail in isolated['arms'].items():
        assert digest(isolated_root / arm / 'batch.out') == detail['batch_out_sha256']
        assert digest(isolated_root / arm / 'batch.err') == detail['batch_err_sha256']
        for row in detail['rows']:
            win = (isolated_root / arm / 'wins' / (row['name'] + '.wins')).read_text().split()
            unit = (isolated_root / arm / 'wins' / (row['name'] + '.units')).read_text().split()
            assert (int(win[0]), int(win[1]), win[2], int(unit[1])) == (row['seed'], row['wt'], row['digest'], row['units'])
    assert next(r for r in off_rows.values() if 'Hydras' in r['name'])['wt'] == 7
    assert next(r for r in on_rows.values() if 'Hydras' in r['name'])['wt'] == 6
    assert next(r for r in off_rows.values() if 'MazesEnd' in r['name'])['wt'] == 5
    assert next(r for r in on_rows.values() if 'MazesEnd' in r['name'])['wt'] == 5
    assert all(on_rows[name]['wt'] == off_rows[name]['wt'] for name in off_rows if 'Hydras' not in name)
    gains_root = ROOT / 'isolated_walker_gains34'
    gains_meta = json.loads((gains_root / 'meta.json').read_text())
    gains_note = json.loads((gains_root / 'archive_manifest.json').read_text())
    assert gains_meta['status'] == 'ENGINE_COMPLETE' and gains_meta['sidecar_exit'] == 0
    assert gains_meta['runner_sha256'] == gains_note['runner_sha256'] == digest(ROOT / 'run-narrow-compound-isolated-walker-gains34.py')
    assert gains_meta['source_file_sha256'] == isolated['source_file_sha256']
    assert gains_meta['binary_sha256'] == isolated['binary_sha256']
    for name, expected_sha in gains_note['files'].items():
        assert digest(gains_root / name) == expected_sha
    fresh = json.loads((ROOT.parent / 'bp-wave-balanced-positive-fresh1542000-complete/result.json').read_text())
    gains = {(r['deck'], r['seed']): r for r in fresh['changes'] if r['delta'] < 0}
    assert len(gains) == 34
    gain_jobs = json.loads((gains_root / 'sidecar/manifest.json').read_text())['jobs']
    assert len(gain_jobs) == 34
    for job in gain_jobs:
        deck = job['name'].split('__', 1)[1].split('_alpha_bloom_c', 1)[0]
        seed = job['seed']
        win = (gains_root / 'sidecar/wins' / (job['name'] + '.wins')).read_text().split()
        assert int(win[0]) == seed and int(win[1]) == gains[deck, seed]['trial_wt']
    published_isolated = json.loads((ROOT / 'published_isolated_walker_sidecar/result.json').read_text())
    assert published_isolated['classification'] == {'better': 7, 'tie': 61, 'worse': 1}
    assert [(row['deck'], row['seed']) for row in published_isolated['new_later_vs_prior_a']] == [
        ('BloodSun', 1541874)]
    assert published_isolated['fd_only_trial'] == []
    subprocess.run([sys.executable, str(ROOT / 'verify-narrow-compound-isolated-walker-published.py'),
                    'published_isolated_walker_sidecar'], check=True)
    unit_output = (ROOT / 'unit-cyclone.out').read_text()
    assert 'test cases:  1 |  1 passed | 0 failed' in unit_output
    assert 'assertions: 22 | 22 passed | 0 failed' in unit_output
    print('verified: focused controls, 34 play gains and exact replays, 248 changed witnesses, fresh exact losses, compound-slot traces and focused repair, published isolated-walker displacement, and Cyclone fixture')


if __name__ == '__main__':
    main()
