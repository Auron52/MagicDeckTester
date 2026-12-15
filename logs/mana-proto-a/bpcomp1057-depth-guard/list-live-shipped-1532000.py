#!/usr/bin/env python3
"""List fully paired A-later chunks while the fourth full population runs."""

import hashlib
import json
from pathlib import Path


S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
ROOT = S8 / 'bpcomp1057dg-full-shipped-1532000'
MANIFEST_SHA = '837f21a25f3dbe08fabc9c3e1550d381a03c2a3d696ad3e0aaa5a101565b8fa9'
SEED_BASE = 1532000


def read_job(name, seed):
    win_path = ROOT / 'wins' / (name + '.wins')
    unit_path = ROOT / 'wins' / (name + '.units')
    if not win_path.exists() or not unit_path.exists():
        return None
    wins = win_path.read_text().splitlines()
    units = unit_path.read_text().splitlines()
    if len(wins) != 10 or len(units) != 10:
        return None  # a worker may still be writing this chunk
    w = {int(parts[0]): int(parts[1]) for line in wins
         if len(parts := line.split()) == 3}
    u = {int(parts[0]): int(parts[1]) for line in units
         if len(parts := line.split()) == 2}
    expected = set(range(seed, seed + 10))
    assert set(w) == set(u) == expected, name
    return w


def main():
    manifest = ROOT / 'manifest.json'
    assert hashlib.sha256(manifest.read_bytes()).hexdigest() == MANIFEST_SHA
    jobs = json.loads(manifest.read_text())['jobs']
    assert len(jobs) == 13800
    decks = sorted({job['name'].split('__', 1)[1].rsplit('_fresh_c', 1)[0] for job in jobs})
    assert len(decks) == 69
    complete_pairs = 0
    later = []
    score = lambda wt: wt if wt > 0 else 9
    for deck in decks:
        for chunk in range(100):
            seed = SEED_BASE + 10 * chunk
            old = read_job(f'old__{deck}_fresh_c{chunk}', seed)
            trial = read_job(f'trial__{deck}_fresh_c{chunk}', seed)
            if old is None or trial is None:
                continue
            complete_pairs += 1
            for game in range(seed, seed + 10):
                if score(trial[game]) > score(old[game]):
                    later.append({'deck': deck, 'seed': game,
                                  'old_wt': old[game], 'A_wt': trial[game]})
    print(json.dumps({'complete_pairs': complete_pairs, 'total_pairs': 6900,
                      'later': later}, indent=2))


if __name__ == '__main__':
    main()
