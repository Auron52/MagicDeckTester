import sys,re,collections
# fcread.py batch.err Yseed X(A|B) rounds...  -> per round, per sample: forecast turns, Y dmg / x_life per turn, kills
err=sys.argv[1]; ys=int(sys.argv[2]); X=sys.argv[3]; rounds=[int(r) for r in sys.argv[4:]]
M=(1<<64)-1
lines=open(err,errors='replace').read().split('\n')
for r in rounds:
    fs=((ys*0x9E3779B97F4A7C15)&M) ^ (r<<32) ^ (0x51 if X=='A' else 0xA7)
    print(f"== round {r} fseed={fs}")
    per=collections.defaultdict(list)
    for l in lines:
        if not l.startswith('[fc-trace] seed=%d '%fs): continue
        m=re.match(r'\[fc-trace\] seed=\d+ sample=(\d+) (.*)',l)
        s,rest=m.groups()
        if rest.startswith('turn') and 'done' in rest:
            mm=re.search(r'turn (\d+) done .*y_life=(-?\d+) x_life=(-?\d+) .*kills=(\d+) x_creatures=\[(.*)\]',rest)
            per[s].append(f"t{mm.group(1)}:x_life={mm.group(3)}")
        elif 'y_hand' in rest or 'y_dmg' in rest:
            per[s].append(rest[:200])
    for s in sorted(per,key=int): print('  s'+s, ' | '.join(per[s]))
