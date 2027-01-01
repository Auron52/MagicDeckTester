#!/usr/bin/env python3
"""MTG_FIT_CAL_ZERO (s12fix-calzero) read-out from a run traced with MTG_P16_TRACE=1 (MTG_P12_FIT_TRACE=1 optional).

usage: calzero.py <batch.err> [deck-substring] [forecast-limit]
Per half-turn ([duel-turn] lines close one), over the model's decisions at the forecast limit: decisions, units, and the
ZERO-CASE calibrations -- a C pass that started with the budget already spent (probe units >= limit), i.e. the ones whose
leafless half counts no leaf. For each: the C units, whether it was cut (status 1), and the first F pass after it.
  flag OFF: C = leafless + rollout half, then F = the FIT pass repeating the d1 rollout pass on a warm TT (the saving);
            a cut C (450K-class) ends the decision.
  flag ON : C = the leafless half only, then F = the deferred rollout half run as the FIT pass (status 1 = the cut stop).
Also echoes the [fit-cal-zero] / [fit-cal-reuse] total lines.
"""
import re, sys

path = sys.argv[1]
want = sys.argv[2] if len(sys.argv) > 2 else "Cyclone"
flim = int(sys.argv[3]) if len(sys.argv) > 3 else 18000
rx16 = re.compile(r'^\[p16\] k=(.*?) s=(\d+) T(\d+) sm=(\d) used=(\d+) limit=(\d+) cd=(-?\d+) n=(\d+) \|(.*)$')


def new():
    return dict(dec=0, used=0, zero=0, zero_cut=0, zero_c=0, zero_f=0, cal=0, cal_units=0, rows=[])


halves, cur, totals = [], new(), []
for ln in open(path, errors='replace'):
    if ln.startswith('[duel-turn]'):
        m = re.search(r'round=(\d+) side=(\S+)', ln)
        cur['label'] = f'r{m.group(1)} {m.group(2)}' if m else '?'
        halves.append(cur); cur = new(); continue
    if ln.startswith('[fit-cal-zero] total') or ln.startswith('[fit-cal-reuse] total'):
        totals.append(ln.strip()); continue
    m = rx16.match(ln)
    if not m or want not in m.group(1) or int(m.group(6)) != flim:
        continue
    cur['dec'] += 1; cur['used'] += int(m.group(5))
    cum, pre, c, f = 0, None, None, None
    for tok in m.group(9).split():
        k = tok[0]; parts = tok[1:].split(':')[1].split('/'); u, st = int(parts[0]), int(parts[2])
        if k == 'C' and c is None:
            pre, c = cum, (u, st); cur['cal'] += 1; cur['cal_units'] += u
        elif k == 'C':
            c = (c[0] + u, max(c[1], st)); cur['cal_units'] += u   # a late (deferred) rollout half: same calibration
        elif k == 'F' and c is not None and f is None:
            f = (u, st)
        cum += u
    if c is not None and pre >= flim:
        cur['zero'] += 1; cur['zero_c'] += c[0]
        if c[1] == 1: cur['zero_cut'] += 1
        if f is not None: cur['zero_f'] += f[0]
        cur['rows'].append(f"T{m.group(3)} used={m.group(5)} C={c[0]}{'(cut)' if c[1] == 1 else ''} "
                           f"F={f[0] if f else '-'}{'(over)' if f and f[1] == 1 else ''}")
if cur['dec']:
    cur['label'] = 'tail'; halves.append(cur)
for h in halves:
    if not h['dec']:
        continue
    print(f"{h.get('label', '?'):>10}: decisions {h['dec']} units {h['used']:,} calibrations {h['cal']} ({h['cal_units']:,}) "
          f"zero-case {h['zero']} (cut {h['zero_cut']}): C {h['zero_c']:,} + first F {h['zero_f']:,}")
    for r in h['rows']:
        print('             ' + r)
for t in totals:
    print(t)
