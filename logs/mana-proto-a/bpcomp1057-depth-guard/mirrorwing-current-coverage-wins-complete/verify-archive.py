import collections
import json
from pathlib import Path
import re


here = Path(__file__).resolve().parent
meta = json.loads((here / 'meta.json').read_text())
assert meta['exit'] == 0
assert meta['binary_sha256'] == '427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f'
saved = json.loads((here / 'result.json').read_text())
wins = {}
for arm in ('off', 'augideal'):
    path = here / 'wins' / f'mirrorwing_dragon@{arm}__g24000.wins'
    rows = [line.split() for line in path.read_text().splitlines()]
    assert len(rows) == 9
    wins[arm] = {int(gi) - 24000: (int(turn), digest) for gi, turn, digest in rows}
assert wins['off'] == wins['augideal']
assert set(wins['off']) == set(range(9))
assert saved['wins_by_gi'] == {
    str(gi): {'turn': turn, 'digest': digest}
    for gi, (turn, digest) in wins['off'].items()
}

pat = re.compile(r'\[mana-oracle\] (ENUM-GAP|ORACLE-GAP) seed=(\d+) '
                 r'job=mirrorwing_dragon@(off|augideal)\S+ gi=(\d+) T(\d+)')
counts = collections.defaultdict(collections.Counter)
for line in (here / 'run.err').read_text().splitlines():
    match = pat.search(line)
    if match:
        cls, seed, arm, gi, turn = match.groups()
        gi, turn = int(gi), int(turn)
        assert int(seed) == 30024000 + gi
        counts[(arm, cls)][(gi, turn)] += 1
for arm in ('off', 'augideal'):
    assert sum(counts[arm, 'ENUM-GAP'].values()) == 18
    assert sum(counts[arm, 'ORACLE-GAP'].values()) == 6
    for cls in ('ENUM-GAP', 'ORACLE-GAP'):
        expected = [{
            'gi': gi, 'turn': turn, 'count': count,
            'native_win_turn': wins[arm][gi][0],
            'earlier_win_possible_from_decision': turn < wins[arm][gi][0],
        } for (gi, turn), count in sorted(counts[arm, cls].items())]
        assert saved['gaps'][f'{arm}_{cls}'] == expected
assert counts['off', 'ENUM-GAP'] == counts['augideal', 'ENUM-GAP']
assert counts['off', 'ORACLE-GAP'] == counts['augideal', 'ORACLE-GAP']
assert all(turn < wins['off'][gi][0] for gi, turn in counts['off', 'ENUM-GAP'])
assert all(turn == wins['off'][gi][0] for gi, turn in counts['off', 'ORACLE-GAP'])
for label in ('mirrorwing-singlecontrol', 'mirrorwing-gateverify'):
    probe = here / label
    assert json.loads((probe / 'meta.json').read_text())['exit'] == 0
    for arm in ('off', 'augideal'):
        for gi in (0, 3, 4, 8):
            path = probe / 'wins' / f'mirrorwing_dragon@{arm}__g24000__gi{gi}.wins'
            game, turn, digest = path.read_text().split()
            assert int(game) == 24000 + gi
            assert (int(turn), digest) == wins[arm][gi]
assert '[sel-gate-exact] refused=0 VIOLATIONS=0' in (
    here / 'mirrorwing-gateverify' / 'run.err').read_text()
print('verified: 18 matching game rows, 18 ENUM-GAP and 6 ORACLE-GAP per arm; '
      '8 single-game rows identical under exact-gate verification')
