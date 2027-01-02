#!/usr/bin/env python3
"""Worst half-turns for the census repros: Cyclone's own search (cpu - dev) and opponents forecasting Cyclone.
Usage: worst_own.py <batch.err>. Non-AB jobs (S11__/S10r__/...) listed apart: they replay with the set's default env."""
import re, sys
turn_re = re.compile(r'^\[duel-turn\] job=(\S+) gi=\d+ round=(\d+) side=([AB]) .*?cpu_ms=(\d+) dev_ms=(\d+)')
rows = []
for line in open(sys.argv[1], errors='replace'):
    m = turn_re.match(line)
    if not m:
        continue
    job, r, s, cpu, dev = m.group(1), int(m.group(2)), m.group(3), int(m.group(4)), int(m.group(5))
    t = job.split('__')
    a, b = (t[2], t[3]) if t[0] == 'AB' else (t[1], t[2])
    me, opp = (a, b) if s == 'A' else (b, a)
    rows.append((job, r, s, me, opp, cpu / 1000, dev / 1000))
for label, pred, key in [
    ('Cyclone own search vs EE', lambda x: x[3] == 'Cyclone' and x[4] == 'EE', lambda x: x[5] - x[6]),
    ('Cyclone own search vs Stompy', lambda x: x[3] == 'Cyclone' and x[4] == 'Stompy', lambda x: x[5] - x[6]),
    ('EE forecasting Cyclone (dev)', lambda x: x[3] == 'EE' and x[4] == 'Cyclone', lambda x: x[6]),
    ('Stompy forecasting Cyclone (dev)', lambda x: x[3] == 'Stompy' and x[4] == 'Cyclone', lambda x: x[6]),
]:
    print('==', label)
    sel = sorted([x for x in rows if pred(x)], key=key, reverse=True)
    for ab in (False, True):
        print('  ', 'AB jobs' if ab else 'non-AB jobs')
        for x in [y for y in sel if y[0].startswith('AB__') == ab][:5]:
            job, r = x[0], x[1]
            upto = sum(y[5] for y in rows if y[0] == job and y[1] <= r)
            print(f'    {job:34s} r{r} side={x[2]} metric={key(x):8.0f}s cpu={x[5]:8.0f}s '
                  f'game-cpu-through-r{r}={upto:8.0f}s')
