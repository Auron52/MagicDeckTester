#!/usr/bin/env python3
"""Reconcile all six exact depth-8 replays to fresh original/A play rows."""
import gzip
import json
from pathlib import Path
import tarfile

HERE = Path(__file__).resolve().parent
FULL = HERE.parent / 'full-candidate-combined-1536000-complete'
with gzip.open(FULL / 'all-games.json.gz', 'rt') as f:
    population = json.load(f)
jobs = json.loads((FULL / 'manifest.json').read_text())['jobs']
result = json.loads((HERE / 'result.json').read_text())
assert result['status'] == 'COMPLETE' and len(result['replays']) == 6
found = []
with tarfile.open(HERE / 'replays.tar.gz', 'r:gz') as tf:
    members = {m.name.lstrip('./'): m for m in tf.getmembers() if m.isfile()}
    for rec in result['replays']:
        deck, seed = rec['deck'], rec['seed']
        folder = f'{deck}-{seed}'
        def read(name):
            return tf.extractfile(members[f'{folder}/{name}']).read().decode()
        manifest = json.loads(read('manifest.json'))
        assert len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['name'].startswith('trial__') and job['seed'] == job['game_index'] == seed
        assert job['games'] == 1 and job['depth'] == 8 and job['budget_ms'] == 0
        assert job['ignore_play_profile'] is True and job['max_turns'] == 8
        source = [x for x in jobs if x['name'].startswith(f'trial__{deck}_')
                  and x['seed'] <= seed < x['seed'] + x['games']]
        assert len(source) == 1
        assert all(job[k] == source[0][k] for k in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
        assert '=== BATCH done (1 jobs, 1 games) ===' in read('batch.out')
        assert 'forecast divergence' not in read('batch.err').lower()
        wr = read(f'wins/{job["name"]}.wins').split()
        ur = read(f'wins/{job["name"]}.units').split()
        assert int(wr[0]) == int(ur[0]) == seed
        wt, digest, units = int(wr[1]), wr[2], int(ur[1])
        assert (wt, digest, units) == (rec['depth8_turn'], rec['depth8_digest'], rec['depth8_units'])
        old = population[deck]['old'][str(seed)]
        trial = population[deck]['trial'][str(seed)]
        assert (old['wt'], trial['wt']) == (rec['original_play_turn'], rec['trial_play_turn'])
        assert trial['wt'] > old['wt'] and wt == old['wt']
        found.append(seed)
assert len(set(found)) == 6
print('OK: six exact depth-8/budget-0 A replays recover all six fresh later games')
