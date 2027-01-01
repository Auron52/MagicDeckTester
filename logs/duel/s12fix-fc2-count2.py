# Estimate, from the r2 la-trace (S10r__Merfolk__EE__00 r4 A, cand Tide Shaper), how many T5-T6 lookahead exits with
# Opalescence in play would hold a Parallax Wave with counters after (d1) fading at the forecast side's upkeep and (d2)
# the refill sync. Read-only reasoning aid; no engine run.
import re, sys, collections
F = sys.argv[1]
wave_re = re.compile(r"Parallax Wave \(opp\)(?:\(\d+\))?\[fc=(\d+)\]")
anim_re = re.compile(r"\(opp\)\(\d+\)|Enchanted Evening\(\d+\)")
grove_re = re.compile(r"Sterling Grove \(opp\)")
blocks = []
cur = None
for line in open(F, errors='replace'):
    if not line.startswith('[la-trace]'):
        continue
    m = re.match(r"\[la-trace\] k=(\d+) T(\d+) (enter|exit)", line)
    if m:
        if m.group(3) == 'enter':
            cur = {'k': int(m.group(1)), 'T': int(m.group(2)), 'enter': line, 'fc': None}
        else:
            if cur is not None:
                cur['exit'] = line
                blocks.append(cur)
            cur = None
        continue
    if cur is not None and line.startswith('[la-trace]   fc_k='):
        cur['fc'] = line
res = collections.Counter()
for b in blocks:
    if b['T'] not in (5, 6):
        continue
    ex_theirs = b['exit'].split('| theirs:')[1]
    if not anim_re.search(ex_theirs):
        continue   # no Opalescence at the exit
    en_theirs = b['enter'].split('| theirs:')[1]
    E = [int(x) for x in wave_re.findall(en_theirs)]
    X = [int(x) for x in wave_re.findall(ex_theirs)]
    new = X[len(E):] if len(X) > len(E) else []
    fcl = b['fc'] or ''
    endv = fcl.split('end=[')[1] if 'end=[' in fcl else ''
    refill = ('Opalescence' in endv) and ('Parallax Wave' in endv) and endv.count('Sterling Grove') <= 1
    opal_at_entry = bool(anim_re.search(en_theirs))
    groves = len(grove_re.findall(en_theirs))
    today = any(x > 0 for x in X)
    for mode, c in (('A_this_upkeep_only', 0), ('B_prior_upkeeps', b['T'] - 4)):
        keep = False
        for e in E:
            e2 = max(0, e - c) if e > 0 else 0
            if e2 == 0:
                continue                      # sacrificed at this upkeep (or earlier)
            if opal_at_entry and groves <= 1 and e2 >= 1 + groves:
                e3 = 4                        # live loop at its upkeep: topped up, then fades
            else:
                e3 = e2 - 1
            if refill:
                e3 = 5                        # (d2) the forecast's loop refilled it this turn
            if e3 > 0:
                keep = True
        if any(x > 0 for x in new):
            keep = True                       # a Wave the view developed in this turn carries the view's counters
        res[(mode, keep)] += 1
    res[('today', today)] += 1
    res[('entry_E', tuple(E) if len(E) < 3 else 'many')] += 1
    res[('refill', refill)] += 1
tot = res[('today', True)] + res[('today', False)]
print('T5-T6 exits with Opalescence:', tot)
print('today wave>0:', res[('today', True)])
for mode in ('A_this_upkeep_only', 'B_prior_upkeeps'):
    print(mode, 'wave>0 after d1+d2:', res[(mode, True)])
print('forecast refills in that turn:', res[('refill', True)])
print('entry Wave counts:', sorted([(k[1], v) for k, v in res.items() if k[0] == 'entry_E'], key=lambda t: -t[1])[:12])
