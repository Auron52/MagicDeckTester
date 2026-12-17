#!/usr/bin/env python3
"""Depth-one replay of every new loss in the completed published screen."""

import datetime
import gzip
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
PUBLISHED = ROOT / 'full-alpha-bloom-1541000-complete'
SCREEN = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-published')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-slotbound-depth1-all-new-losses')
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    assert json.loads((SCREEN / 'meta.json').read_text())['status'] == 'ENGINE_COMPLETE'
    prior = json.load(gzip.open(PUBLISHED / 'all-games.json.gz', 'rt'))
    templates = json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
    losses = []
    for path in (SCREEN / 'wins').glob('trial__*.wins'):
        deck = path.stem.removeprefix('trial__').rsplit('_alpha_bloom_c', 1)[0]
        lines = path.read_text().splitlines()
        assert len(lines) == 10, path
        for seed_text, turn_text, digest in map(str.split, lines):
            seed = int(seed_text)
            old = prior[deck]['trial'][seed_text]
            if score(int(turn_text)) > score(old['wt']):
                losses.append({'deck': deck, 'seed': seed,
                               'prior_a': old, 'depth2_wt': int(turn_text),
                               'depth2_digest': digest})
    losses.sort(key=lambda x: (x['deck'], x['seed']))
    assert len(losses) >= 5
    jobs = []
    for row in losses:
        matches = [job for job in templates if job['name'].startswith(f"trial__{row['deck']}_alpha_bloom_c")
                   and job['seed'] <= row['seed'] < job['seed'] + job['games']]
        assert len(matches) == 1, row
        jobs.append(dict(matches[0], name=f"depth1__{row['deck']}_{row['seed']}",
                         seed=row['seed'], game_index=row['seed'], games=1))
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = json.loads((ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/meta.json').read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='6', MTG_BP_DEPTH='1', MTG_BP_DEPTH_ONLY_TURN='0',
                 MTG_MANA_WAVE_TAIL='0', MTG_MANA_WAVE_CADENCE='3',
                 MTG_MANA_WAVE_BURST='16', MTG_MANA_WAVE_EARLY_PCT='1',
                 MTG_BP_WAVE_RESERVE_PCT='10', MTG_BP_WAVE_RESERVE_MAX_TURN='0',
                 MTG_BP_WAVE_RESERVE_MAX_UNSCANNED='1',
                 MTG_BP_WAVE_RESERVE_MAX_SLOTS='4')
    env = {key: val for key, val in os.environ.items() if not key.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary_sha256': sha(BINARY),
            'published_all_games_sha256': sha(PUBLISHED / 'all-games.json.gz'),
            'source_manifest_sha256': sha(PUBLISHED / 'manifest.json'),
            'manifest_sha256': sha(manifest), 'runner_sha256': sha(Path(__file__)),
            'flags': flags, 'workers': 1, 'losses': losses}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                 '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE,
                                env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, 'losses', len(losses), flush=True)
        rc = proc.wait()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    assert rc == 0
    result = []
    for row, job in zip(losses, jobs):
        win = (OUT / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit = (OUT / 'wins' / (job['name'] + '.units')).read_text().split()
        result.append(dict(row, depth1_wt=int(win[1]), depth1_digest=win[2],
                           depth1_units=int(unit[1]),
                           matches_prior_a=(int(win[1]) == row['prior_a']['wt']
                                            and win[2] == row['prior_a']['digest'])))
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print('restored_exact', sum(row['matches_prior_a'] for row in result), 'of', len(result), flush=True)


if __name__ == '__main__':
    main()
