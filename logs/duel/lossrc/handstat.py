import collections
S='/workspaces/MagicDeckTester/build/scratch/duel/exp2'
win={}; hand={}; ohand={}; rnd={}
for l in open(S+'/batch.err'):
    if l.startswith('[duel] job=B__'):
        d=dict(kv.split('=',1) for kv in l.split()[1:]); win[d['job']]=d['winner']=='A'; rnd[d['job']]=int(d['round'])
    elif l.startswith('[duel-cost] job=B__'):
        d=dict(kv.split('=',1) for kv in l.split()[1:] if '=' in kv)
        n=len(d['hand'].split(',')) if d.get('hand') else 0
        (hand if d['side']=='A' else ohand)[d['job']]=n
agg=collections.defaultdict(lambda: collections.Counter())
for j,w in win.items():
    deck=j.split('__')[1]
    agg[deck][(hand[j],w)]+=1
    agg['ALL'][(hand[j],w)]+=1
for deck,c in sorted(agg.items()):
    out=[]
    for h in (7,6,5,4):
        n=c[(h,True)]+c[(h,False)]
        if n: out.append(f"{h}:{n} win {100*c[(h,True)]/n:.0f}%")
    print(deck, ' | '.join(out))
oc=collections.Counter((ohand[j]) for j in win); print('opp hand sizes',sorted(oc.items()))
