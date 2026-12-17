#!/usr/bin/env python3
"""Require an actual Jorn attack in a merged duel batch replay."""
import json
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
seed = int(sys.argv[2])
game_index = int(sys.argv[3])
trace = json.loads(path.read_text())
side = trace['sides']['B']
if (side['seed'], side['gameIndex']) != (seed, game_index):
    raise SystemExit(f'wrong Snow deal: {side}')
attacks = [step for step in trace['steps']
           if step.get('kind') == 'DECLARE_ATTACK' and step.get('actor') == 'B'
           and 'Jorn, God of Winter' in step.get('text', '')]
if not attacks:
    raise SystemExit('no Jorn declaration in this replay')
print(f'PASS: {len(attacks)} Jorn attacks; B seed={seed} game_index={game_index}; '
      f'rounds={[step["round"] for step in attacks]}')
