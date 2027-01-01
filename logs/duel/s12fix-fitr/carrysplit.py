#!/usr/bin/env python3
"""THE FIT R CARRY (s12fix-fitr) offline estimate from a baseline run traced with MTG_P16_TRACE=1 MTG_P12_FIT_TRACE=1.

usage: carrysplit.py <batch.err> [deck-substring] [forecast-limit]
Per half-turn ([duel-turn] lines close one), over the model decisions at the forecast limit (the forecaster's model budget):
decisions, units, the calibrations (C passes) and their units -- what MTG_DUEL_FC_R_CARRY removes from every half-turn after
the first -- and, for each calibrating decision, the FIT depth the walk picked (dpass_cal, from its [p12fit] line) against the
depth the same walk picks with a carried R (the median R of the previous half-turn's [p12fit] lines, an ESTIMATE of world 0's
final R) and the budget left BEFORE the calibration (limit - the probe's units): dpass_carry.
A [p12fit] line is paired with its [p16] line by turn and `used` (= the probe's units + the calibration's).
"""
import re, sys, collections, statistics

path = sys.argv[1]
want = sys.argv[2] if len(sys.argv) > 2 else "Cyclone"
flim = int(sys.argv[3]) if len(sys.argv) > 3 else 18000
ALPHA = 1.10
rx16 = re.compile(r'^\[p16\] k=(.*?) s=(\d+) T(\d+) sm=(\d) used=(\d+) limit=(\d+) cd=(-?\d+) n=(\d+) \|(.*)$')
rx12 = re.compile(r'^\[p12fit\] T(\d+) committed=(\d+) dpass=(\d+) R=([\d.]+) rem=(\d+) used=(\d+) limit=(\d+) gate=(\d+) '
                  r'ladder=(\d) est:(.*)$')
rxest = re.compile(r'd(\d+)=(\d+)\(c(\d+),l(\d+)\)')

halves = []      # per half-turn: dict
cur = None


def new_half():
    return {'dec': 0, 'used': 0, 'lim': 0, 'cal': 0, 'cal_units': 0, 'f_units': 0, 'p16': [], 'p12': [], 'label': ''}


cur = new_half()
for ln in open(path, errors='replace'):
    if ln.startswith('[duel-turn]'):
        m = re.search(r'round=(\d+) side=(\S+)', ln)
        cur['label'] = f'r{m.group(1)} {m.group(2)}' if m else '?'
        halves.append(cur)
        cur = new_half()
        continue
    m = rx16.match(ln)
    if m and want in m.group(1) and int(m.group(6)) == flim:
        used, lim, T = int(m.group(5)), int(m.group(6)), int(m.group(3))
        cur['dec'] += 1; cur['used'] += used; cur['lim'] += lim
        cum = 0; pre_c = None; c_units = 0
        for tok in m.group(9).split():
            k = tok[0]; u = int(tok[1:].split(':')[1].split('/')[0])
            if k == 'C':
                cur['cal'] += 1; cur['cal_units'] += u; pre_c = cum; c_units = u
            if k == 'F':
                cur['f_units'] += u
            cum += u
        if pre_c is not None:
            cur['p16'].append((T, pre_c, pre_c + c_units, c_units))
        continue
    m = rx12.match(ln)
    if m:
        est = {int(a): (int(c), int(l)) for a, _, c, l in rxest.findall(m.group(10))}
        cur['p12'].append({'T': int(m.group(1)), 'dpass': int(m.group(3)), 'R': float(m.group(4)), 'rem': int(m.group(5)),
                           'used': int(m.group(6)), 'lim': int(m.group(7)), 'est': est})
if cur['dec']:
    cur['label'] = 'tail'
    halves.append(cur)


def walk(est, R, rem):
    gate = ALPHA * rem
    dp = 1
    for d in sorted(est, reverse=True):
        c, l = est[d]
        if c > 0 and c + R * l <= gate:
            return d
    return dp


prev_R = None
tot = collections.Counter()
for h in halves:
    if h['dec'] == 0:
        continue   # a half-turn with no forecast decision of this model (e.g. the model's own real turn): the carry stays
    same = n = both1 = 0
    rows = []
    for (T, pre, post, cu) in h['p16']:
        cand = [p for p in h['p12'] if p['T'] == T and p['used'] == post and p['lim'] == flim]
        if not cand or prev_R is None:
            continue
        p = cand[0]
        rem_pre = max(0, flim - pre)
        dc = walk(p['est'], prev_R, rem_pre)
        n += 1; same += (dc == p['dpass']); both1 += (dc == 1 and p['dpass'] == 1)
        rows.append(f"T{T} rem_pre={rem_pre} R_cal={p['R']:.0f} dpass_cal={p['dpass']} dpass_carry={dc}")
    print(f"{h['label']:>12}: decisions={h['dec']} used={h['used']} x{h['used']/max(1,h['lim']):.2f} "
          f"calibrations={h['cal']} cal_units={h['cal_units']} ({h['cal_units']/max(1,h['used']):.1%}) F_units={h['f_units']} "
          f"| carry R~{prev_R if prev_R is None else round(prev_R)}: paired={n} same_dpass={same} both_d1={both1}")
    for r in rows[:12]:
        print('              ' + r)
    tot['dec'] += h['dec']; tot['used'] += h['used']; tot['cal_units'] += h['cal_units']; tot['cal'] += h['cal']
    Rs = [p['R'] for p in h['p12'] if p['lim'] == flim]
    if Rs: prev_R = statistics.median(Rs)
print(f"total: decisions={tot['dec']} used={tot['used']} calibrations={tot['cal']} cal_units={tot['cal_units']}")
