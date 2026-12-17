#!/usr/bin/env python3
"""Same-binary depth-one/two ablation on the four other early broad losses."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-loss4-depth')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'
SEEDS = [('PreventDamage', 1541318), ('LandfallElementals', 1541205),
         ('StompySurprise', 1541937), ('UnpredictableCyclone', 1541030)]


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    source = ROOT / 'full-alpha-bloom-1541000-complete/manifest.json'
    templates = json.loads(source.read_text())['jobs']
    flags = json.loads((ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json').read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='6', MTG_MANA_WAVE_TAIL='0',
                 MTG_MANA_WAVE_CADENCE='3', MTG_MANA_WAVE_BURST='16',
                 MTG_MANA_WAVE_EARLY_PCT='1', MTG_BP_WAVE_RESERVE_PCT='10',
                 MTG_BP_WAVE_RESERVE_MAX_TURN='0', MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='1',
                 MTG_BP_WAVE_RESERVE_MAX_SLOTS='4')
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary_sha256': sha(BINARY),
            'source_manifest_sha256': sha(source), 'runner_sha256': sha(Path(__file__)),
            'seeds': SEEDS, 'arms': {}, 'workers': 1}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for label, depth, onlyturn in [('depth1', '1', '0'), ('depth2turn3', '2', '3')]:
        group = OUT / label
        group.mkdir()
        jobs = []
        for deck, seed in SEEDS:
            matches = [job for job in templates if job['name'].startswith(f'trial__{deck}_alpha_bloom_c')
                       and job['seed'] <= seed < job['seed'] + job['games']]
            assert len(matches) == 1, (deck, seed)
            jobs.append(dict(matches[0], name=f'{label}__{deck}_{seed}', seed=seed,
                             game_index=seed, games=1))
        manifest = group / 'manifest.json'
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
        arm_flags = dict(flags, MTG_BP_DEPTH=depth, MTG_BP_DEPTH_ONLY_TURN=onlyturn)
        env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
        env.update(arm_flags)
        meta['arms'][label] = {'status': 'RUNNING', 'flags': arm_flags,
                               'manifest_sha256': sha(manifest)}
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        with (group / 'batch.out').open('w') as stdout, (group / 'batch.err').open('w') as stderr:
            proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                     '--game-log-dir', str(group / 'wins')], cwd=SOURCE,
                                    env=env, stdout=stdout, stderr=stderr)
            meta['arms'][label]['engine_pid'] = proc.pid
            (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
            rc = proc.wait()
        rows = {}
        for job in jobs:
            win = (group / 'wins' / (job['name'] + '.wins')).read_text().split()
            unit = (group / 'wins' / (job['name'] + '.units')).read_text().split()
            rows[job['name'].split('__', 1)[1]] = {'win_turn': int(win[1]),
                                                  'digest': win[2], 'units': int(unit[1])}
        meta['arms'][label].update(status='COMPLETE' if rc == 0 else 'FAILED', exit=rc,
                                   rows=rows, finished_utc=now())
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, rows, flush=True)
        assert rc == 0
    meta['status'] = 'COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
