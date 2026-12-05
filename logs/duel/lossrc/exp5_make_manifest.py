#!/usr/bin/env python3
"""exp5 (eighth duel agent, 2026-12-05): the two model fixes against R, ONE pooled batch over exp4's R pairs.
Arms (race on, every other duel default as in exp4's R):
  R0  = R with respond off (the sorcery-speed exp4 R; must replay exp4's R byte for byte),
  RW  = R with respond on (Parallax Wave at instant speed in the opponent's combat, Force of Vigor vs the cycle),
  RD  = R with develop on (both sides' lookaheads see the other's forecast development), respond off,
  RDW = both."""
import json, sys, copy, collections
src, dst = sys.argv[1], sys.argv[2]
m = json.load(open(src))
jobs = m['jobs'] if isinstance(m, dict) else m
out = []
for j in jobs:
    if j['name'].split('__')[0] != 'R':
        continue
    for tag, extra in (('R0', {'respond': 'off'}), ('RW', {'respond': 'on'}),
                       ('RD', {'respond': 'off', 'develop': 'on'}), ('RDW', {'respond': 'on', 'develop': 'on'})):
        k = copy.deepcopy(j)
        k['name'] = tag + j['name'][1:]
        k['duel'].update(extra)
        out.append(k)
res = {'jobs': out} if isinstance(m, dict) else out
json.dump(res, open(dst, 'w'), indent=0)
print(len(out), collections.Counter(x['name'].split('__')[0] for x in out))
