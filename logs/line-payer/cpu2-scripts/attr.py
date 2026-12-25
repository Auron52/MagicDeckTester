#!/usr/bin/env python3
# Attribute folded perf stacks to line-payer buckets (outermost line-payer frame wins, then the innermost leaf class).
import sys
from collections import Counter
f = sys.argv[1]
tot = 0
b = Counter(); leaf = Counter()
KEYS = [
 ('OneCastPay', 'linepay::OneCastPay'),
 ('DemandCheck', 'LinePayDemandWalk'),
 ('WalkPass2', 'linepay::WalkLinePay'),
 ('HookA', 'linepay::(anonymous namespace)::HookA'),
 ('CastPre', 'linepay::CastPre'),
 ('CastPost', 'linepay::CastPost'),
 ('PinPay', 'linepay::PinPay'),
 ('FrameScope', 'linepay::FrameScope'),
 ('LiveScope', 'linepay::LiveScope'),
 ('WalkFrame', 'linepay::WalkFrame'),
]
for line in open(f):
    st, n = line.rsplit(' ', 1); n = int(n); tot += n
    fr = st.split(';')
    tag = None
    for i, x in enumerate(fr):
        for k, pat in KEYS:
            if x.startswith(pat):
                tag = k; break
        if tag: break
    if tag is None:
        # the wrapper's own work: frames directly in ApplyPlanDirect (not Body/Once)
        if fr and fr[-1] in ('GameState::operator=', 'ApplyPlanDirect') or any(x == 'ApplyPlanDirect' for x in fr[-3:]):
            if 'ApplyPlanDirect' in fr[-3:]:
                tag = 'Wrapper(entry copy etc.)'
    if tag:
        b[tag] += n
        leaf[(tag, fr[-1][:60])] += n
print('total samples', tot)
for k, v in b.most_common(): print(f'{k:28s} {v:7d} {100.0*v/tot:6.2f}%')
if len(sys.argv) > 2:
    for (k, l), v in leaf.most_common(int(sys.argv[2])): print(f'  {k:12s} {l:60s} {v:6d} {100.0*v/tot:5.2f}%')
