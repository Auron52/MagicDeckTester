#!/usr/bin/env python3
"""Split [p16] decision lines into pass kinds and attribute the units past the decision limit.

usage: p16split.py <batch.err> [deck-substring]
Pass kinds: P leafless ladder pass, H rollout ladder pass, C FIT R-calibration, F FIT pass, L FIT climb pass.
'over' = the units of each pass that lie beyond the decision's limit, walking the passes in order.
"""
import re, sys, collections

path = sys.argv[1]
want = sys.argv[2] if len(sys.argv) > 2 else "Cyclone"
only_lim = int(sys.argv[3]) if len(sys.argv) > 3 else 0
rx = re.compile(r'^\[p16\] k=(.*?) s=(\d+) T(\d+) sm=(\d) used=(\d+) limit=(\d+) cd=(-?\d+) n=(\d+) \|(.*)$')
tot = collections.Counter(); over = collections.Counter(); cnt = collections.Counter()
ndec = 0; nbind = 0; used_all = 0; lim_all = 0
calib_at_zero = 0; calib_n = 0; calib_rem = []
f_after_exhaust = 0; f_n = 0
ratios = []
per_turn = collections.defaultdict(lambda: [0, 0, 0])
for ln in open(path, errors='replace'):
    m = rx.match(ln)
    if not m or want not in m.group(1):
        continue
    used, lim = int(m.group(5)), int(m.group(6))
    if only_lim and lim != only_lim:
        continue
    T = int(m.group(3))
    ndec += 1; used_all += used; lim_all += lim
    if used > lim: nbind += 1
    ratios.append(used / lim)
    per_turn[T][0] += 1; per_turn[T][1] += used; per_turn[T][2] += lim
    cum = 0
    for tok in m.group(9).split():
        k = tok[0]; parts = tok[1:].split(':')
        d = int(parts[0]); u, leaf, st, dvs, win = (int(x) for x in parts[1].split('/'))
        if k == 'C':
            calib_n += 1; calib_rem.append(lim - cum)
            if cum >= lim: calib_at_zero += 1
        if k == 'F':
            f_n += 1
            if cum >= lim: f_after_exhaust += 1
        beyond = max(0, cum + u - max(lim, cum))
        tot[k] += u; over[k] += beyond; cnt[k] += 1
        cum += u
print(f'decisions={ndec} bound(used>limit)={nbind} used={used_all} limit={lim_all} ratio={used_all/max(1,lim_all):.2f} '
      f'max={max(ratios) if ratios else 0:.1f}')
print('per turn: ' + ' '.join(f'T{t}:n={v[0]} x{v[1]/v[2]:.2f}' for t, v in sorted(per_turn.items())))
over_all = sum(over.values())
for k in sorted(tot):
    print(f'  {k}: passes={cnt[k]:4d} units={tot[k]:9d} ({tot[k]/max(1,used_all):5.1%})  past-limit={over[k]:9d} '
          f'({over[k]/max(1,over_all):5.1%} of the overrun)')
print(f'calibrations={calib_n}, started with the budget already spent: {calib_at_zero}; '
      f'remaining at start (min/median/max): '
      + (f'{min(calib_rem)}/{sorted(calib_rem)[len(calib_rem)//2]}/{max(calib_rem)}' if calib_rem else '-'))
print(f'FIT passes={f_n}, started with the budget already spent: {f_after_exhaust}')
