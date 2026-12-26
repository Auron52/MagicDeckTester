#!/usr/bin/env python3
"""Self-test of test/duel_replay_check.py's repeat / label checks (set6 review row B, 2026-12-26).

usage: python3 test/duel_replay_check_test.py      (exit 0 = pass)

Builds two tiny synthetic replays (one with each set6 log defect, one clean) and asserts the checker flags exactly
the defects: a DRAW logged twice in a row, a SYNC whose life events overshoot the message (a doubled damage event), a
DISCARD of a battlefield card (a sacrifice), and an "[fd] ... chose no cast" Why line.
"""
import json
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import duel_replay_check as drc  # noqa: E402


def board(hand=(), bf=(), lib=10, life=20):
    return {'hand': [{'card': c} for c in hand], 'graveyard': [], 'exile': [],
            'battlefield': [{'card': c} for c in bf], 'library': lib, 'life': life}


def replay(defects):
    a0 = board(hand=(1, 2), bf=(3,))
    b0 = board(hand=(11,))
    steps = [
        {'kind': 'KEEP', 'actor': 'A', 'action': {}, 'boards': {'A': a0, 'B': b0}},
        {'kind': 'KEEP', 'actor': 'B', 'action': {}, 'boards': {'A': a0, 'B': b0}},
        {'kind': 'TURN', 'actor': 'A', 'action': {}, 'boards': {'A': a0, 'B': b0}},
        {'kind': 'DRAW', 'actor': 'A', 'action': {'type': 'DRAW', 'card': 4, 'cardName': 'X'},
         'boards': {'A': board(hand=(1, 2, 4), bf=(3,), lib=9), 'B': b0}},
    ]
    a1 = board(hand=(1, 2, 4), bf=(3,), lib=9)
    acts_a = [{'type': 'DRAW', 'card': 4, 'cardName': 'X'}]
    if defects:
        steps.append({'kind': 'DRAW', 'actor': 'A', 'action': {'type': 'DRAW', 'card': 4, 'cardName': 'X'},
                      'boards': {'A': a1, 'B': b0}})
        acts_a.append({'type': 'DRAW', 'card': 4, 'cardName': 'X'})
        # Waterlogged Grove (card 3) sacrificed to draw, recorded as a DISCARD
        a2 = dict(a1, battlefield=[], graveyard=[{'card': 3}])
        steps.append({'kind': 'DISCARD', 'actor': 'A', 'action': {'type': 'DISCARD', 'card': 3, 'cardName': 'G'},
                      'boards': {'A': a2, 'B': b0},
                      'why': ['[fd] A T1 full-line (hybrid) d6: 7 passes, committed pass 7; chose no cast (no win)']})
        acts_a.append({'type': 'DISCARD', 'card': 3, 'cardName': 'G'})
        a1 = a2
    text = 'life events: dmg3 dmg3 rest3 -3' if defects else 'life events: dmg3 -3'
    b1 = dict(b0, life=17)
    steps.append({'kind': 'SYNC', 'actor': 'A', 'action': {}, 'text': text, 'boards': {'A': a1, 'B': b1}})
    steps.append({'kind': 'GAME_OVER', 'actor': 'A', 'action': {'winner': 'A'}, 'boards': {'A': a1, 'B': b1}})
    for i, s in enumerate(steps):
        s['seq'] = i
        s['round'] = 1
    side = {'A': {'turns': [{'actions': acts_a}], 'mulliganSequence': [{}]},
            'B': {'turns': [{'actions': []}], 'mulliganSequence': [{}]}}
    return {'steps': steps, 'result': {'winner': 'A'}}, side


def run(defects):
    with tempfile.TemporaryDirectory() as td:
        d, side = replay(defects)
        p = Path(td) / 'x_gi1_duel.json'
        p.write_text(json.dumps(d))
        for s in 'AB':
            (Path(td) / f'x_gi1_{s}.json').write_text(json.dumps(side[s]))
        errs, _notes, _n = drc.check_replay(p)
        return errs


def main():
    bad = run(True)
    want = ['logged twice in a row', 'a damage event recorded twice', 'a sacrifice, not a discard', 'chose no cast']
    ok = True
    for w in want:
        if not any(w in e for e in bad):
            print(f'FAIL: no error containing "{w}"; got {bad}')
            ok = False
    clean = run(False)
    if clean:
        print(f'FAIL: the clean replay has errors: {clean}')
        ok = False
    print('ok' if ok else 'FAILED')
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
