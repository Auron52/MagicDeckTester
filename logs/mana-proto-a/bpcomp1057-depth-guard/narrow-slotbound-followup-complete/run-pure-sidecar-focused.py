#!/usr/bin/env python3
"""Focused gate for the read-only compound sidecar probe (branch wip/mana-proto-a-pure-sidecar-20261217).

One pooled batch per arm: the ten isolated-walker focused controls, Blood Sun 1541874 (the
isolated-walker published loss) and the 34 fresh A-earlier games, all one game each, on one
binary with the exact published-screen flags. Arms: off (all compound switches 0) and sidecar.
usage: run-pure-sidecar-focused.py <out-label> [binary]
"""

import datetime
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
SOURCE = Path(os.environ.get('PS_SOURCE', '/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-pure-sidecar-20261217'))
FOCUSED = HERE / 'isolated_walker_focused'
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
PUBLISHED = SCRATCH / 'narrow-compound-isolated-walker-published-sidecar'
COMPOUND = ('MTG_MANA_COMPOUND_EARLY', 'MTG_MANA_COMPOUND_SIDECAR', 'MTG_MANA_COMPOUND_NOW_ONLY')


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def one(job, name, seed):
    return dict(job, name=name, games=1, seed=seed, game_index=seed)


def main():
    label = sys.argv[1]
    binary = Path(sys.argv[2]) if len(sys.argv) > 2 else SOURCE / 'build/Release/mtg'
    out = SCRATCH / f'pure-sidecar-focused-{label}'
    assert not out.exists(), out
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    published = json.loads((PUBLISHED / 'meta.json').read_text())
    assert published['status'] == 'ENGINE_COMPLETE'
    pub_jobs = json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
    jobs = [dict(j) for j in json.loads((FOCUSED / 'manifest.json').read_text())['jobs']]
    assert len(jobs) == 10
    blood = next(j for j in pub_jobs if j['name'] == 'trial__BloodSun_alpha_bloom_c87')
    jobs.append(one(blood, 'publoss__BloodSun_1541874', 1541874))
    fresh = json.loads((FRESH / 'result.json').read_text())
    gains = [r for r in fresh['changes'] if r['delta'] < 0]
    assert len(gains) == fresh['earlier'] == 34
    fresh_jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    expect = {}
    for row in gains:
        deck, seed = row['deck'], row['seed']
        m = [j for j in fresh_jobs if j['name'].startswith(f'trial__{deck}_alpha_bloom_c')
             and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(m) == 1, row
        name = f"gain__{deck}_{seed}"
        jobs.append(one(m[0], name, seed))
        expect[name] = {'wt': row['trial_wt'], 'digest': row['trial_digest']}
    assert len(jobs) == 45 and len({j['name'] for j in jobs}) == 45
    out.mkdir(parents=True)
    manifest = out / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    threads = min(len(os.sched_getaffinity(0)), int(os.environ.get('PS_THREADS', '2')))
    meta = {'started_utc': now(), 'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip(),
            'binary': str(binary), 'binary_sha256': sha(binary), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'threads': threads, 'flags': published['flags'], 'arms': {}}
    arms = os.environ.get('PS_ARMS', 'off,sidecar').split(',')
    for arm_name in arms:
        arm = out / arm_name
        arm.mkdir()
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(published['flags'])
        env['MTG_RSS_CAP_GB'] = os.environ.get('MTG_RSS_CAP_GB', '12')
        for k in COMPOUND:
            env[k] = '1' if arm_name == 'sidecar' else '0'
        with (arm / 'batch.out').open('w') as so, (arm / 'batch.err').open('w') as se:
            rc = subprocess.run([str(binary), '--batch', str(manifest), '--threads', str(threads),
                                 '--game-log-dir', str(arm / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se).returncode
        assert rc == 0, (arm_name, rc)
        rows = {}
        for j in jobs:
            s, wt, dg = (arm / 'wins' / (j['name'] + '.wins')).read_text().split()
            us, units = (arm / 'wins' / (j['name'] + '.units')).read_text().split()
            assert int(s) == int(us) == j['seed']
            rows[j['name']] = {'seed': j['seed'], 'wt': int(wt), 'digest': dg, 'units': int(units)}
        meta['arms'][arm_name] = rows
        print(arm_name, 'done', flush=True)
    # Reconcile against the recorded expectations.
    prior = json.loads((FOCUSED / 'result.json').read_text())['arms']
    want = {}
    for r in prior['off']['rows']:
        want[r['name']] = {'off': (r['wt'], r['digest'])}
    for r in prior['sidecar']['rows']:
        want[r['name']]['isolated_sidecar'] = (r['wt'], r['digest'])
    want['publoss__BloodSun_1541874'] = {'off': (6, '50f8c718dd4045e0'), 'isolated_sidecar': (7, 'ba60031a9a000fe2')}
    summary = {}
    for arm_name, rows in meta['arms'].items():
        s = {'units': sum(r['units'] for r in rows.values()), 'focused': {}, 'gains_turn_kept': 0,
             'gains_digest_kept': 0, 'gains_lost': []}
        for name, r in rows.items():
            if name in expect:
                e = expect[name]
                s['gains_turn_kept'] += r['wt'] == e['wt']
                s['gains_digest_kept'] += r['digest'] == e['digest']
                if r['wt'] != e['wt']:
                    s['gains_lost'].append({'name': name, 'wt': r['wt'], 'a_wt': e['wt']})
            else:
                s['focused'][name] = {'wt': r['wt'], 'digest': r['digest'], 'units': r['units'], 'prior': want.get(name)}
        summary[arm_name] = s
    meta['summary'] = summary
    meta['finished_utc'] = now()
    (out / 'result.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps(summary, indent=1), flush=True)


if __name__ == '__main__':
    main()
