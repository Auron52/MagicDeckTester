#!/usr/bin/env python3
"""Require complete fresh d8/b0 wins and recovery against every alias target."""
import json
from pathlib import Path

S = Path('/workspaces/MagicDeckTester/build/scratch/claude-orchard')
jobs = json.loads((S / 'codex26-d8-all-slower.json').read_text())['jobs']
requirements = json.loads((S / 'codex26-d8-all-slower-requirements.json').read_text())
assert len({job['name'] for job in jobs}) == len(jobs), 'Duplicate job name'
assert set(requirements) == {job['name'] for job in jobs}, 'Requirement coverage'
results = []
for job in jobs:
    name = job['name']
    assert job['games'] == 1 and job['depth'] == 8 and job['budget_ms'] == 0
    assert job['ignore_play_profile'] is True
    lines = [line.split() for line in (S / 'codex26-d8-all-slower/w' / (name + '.wins')).read_text().splitlines() if line.strip()]
    assert len(lines) == 1, (name, 'missing or duplicate result')
    gi, turn = map(int, lines[0][:2])
    assert gi == job.get('game_index', 0), (name, 'wrong physical game index')
    abandoned = S / 'codex26-d8-all-slower/w' / (name + '.abandoned')
    assert not abandoned.exists() or not abandoned.read_text().strip(), (name, 'abandoned d8 proof')
    requirement = requirements[name]
    target = requirement['required_turn']
    assert target == min(alias['old_turn'] for alias in requirement['aliases']) and target > 0
    recovered = 0 < turn <= target
    results.append(dict(name=name, game_index=gi, turn=turn, required_turn=target,
                        recovered=recovered, aliases=requirement['aliases']))
    print(name, 'turn', turn, 'required<=', target, 'PASS' if recovered else 'FAIL')
passed = all(row['recovered'] for row in results)
(S / 'codex26-d8-all-slower-results.json').write_text(json.dumps(dict(pass_d8=passed, games=len(results), results=results), indent=1) + '\n')
print('D8_RECOVERY_PASS', passed, 'games', len(results))
raise SystemExit(0 if passed else 1)
