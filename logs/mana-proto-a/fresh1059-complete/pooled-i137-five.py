#!/usr/bin/env python3
"""Recompute the current-i137 cohort from archived per-game records."""
from collections import defaultdict
from datetime import datetime, timezone
from pathlib import Path
import gzip
import json

root = Path(__file__).resolve().parent.parent
names = ('fresh1049', 'fresh1051', 'fresh1055', 'fresh1057', 'fresh1059')
sha = '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
tree = 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
score = lambda wt: wt if wt > 0 else 9
by_deck = defaultdict(int)
by_deck_cpu = defaultdict(lambda: [0, 0])
old_cpu = trial_cpu = 0
per_pop = {}
for name in names:
    p = root / f'{name}-complete'
    meta = json.loads((p / 'meta.json').read_text())
    result = json.loads((p / 'result.json').read_text())
    assert meta['status'] == result['status'] == 'COMPLETE'
    assert meta['binary_sha256'] == result['binary_sha256'] == sha
    assert meta['source_tree'] == result['source_tree'] == tree
    with gzip.open(p / 'all-games.json.gz', 'rt') as f:
        games = json.load(f)
    assert len(games) == 69
    po = pt = 0
    for deck, arms in games.items():
        old, trial = arms['old'], arms['trial']
        assert len(old) == len(trial) == 1000 and old.keys() == trial.keys()
        delta = sum(score(trial[s]['wt']) - score(old[s]['wt']) for s in old)
        assert delta == round(result['decks'][deck]['paired_delta_mean'] * 1000)
        by_deck[deck] += delta
        deck_old_cpu = sum(g['cpu_ns'] for g in old.values())
        deck_trial_cpu = sum(g['cpu_ns'] for g in trial.values())
        by_deck_cpu[deck][0] += deck_old_cpu
        by_deck_cpu[deck][1] += deck_trial_cpu
        po += deck_old_cpu
        pt += deck_trial_cpu
    assert abs(pt / po - result['per_game_thread_cpu_ratio']) < 1e-10
    per_pop[name] = {'thread_cpu_old_ns': po, 'thread_cpu_trial_ns': pt, 'thread_cpu_ratio': pt / po}
    old_cpu += po
    trial_cpu += pt
out = {
    'populations': list(names),
    'source_tree': tree,
    'binary_sha256': sha,
    'seeds_per_arm_per_deck': 5000,
    'deck_counts': {'better': sum(v < 0 for v in by_deck.values()),
                    'tie': sum(v == 0 for v in by_deck.values()),
                    'worse': sum(v > 0 for v in by_deck.values())},
    'summed_turn_delta_by_deck': dict(sorted(by_deck.items())),
    'thread_cpu_by_deck_ns': {deck: {'old': pair[0], 'trial': pair[1], 'ratio': pair[1] / pair[0]}
                              for deck, pair in sorted(by_deck_cpu.items())},
    'thread_cpu_old_ns': old_cpu,
    'thread_cpu_trial_ns': trial_cpu,
    'thread_cpu_ratio': trial_cpu / old_cpu,
    'per_population': per_pop,
    'generated_utc': datetime.now(timezone.utc).isoformat(),
}
q = Path(__file__).with_suffix('.json')
q.write_text(json.dumps(out, indent=2) + '\n')
print(f"{q}: {out['deck_counts']}, CPU ratio {out['thread_cpu_ratio']:.9f}")
