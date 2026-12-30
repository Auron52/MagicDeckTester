import collections,lib
G=lib.load('abd1')
arms=collections.defaultdict(dict)
for j,g in G.items():
    p=j.split('__'); arms[p[1]]['__'.join(p[2:])]=g
ctl=arms['ctl']
print('ctl games',len(ctl))
for a,d in arms.items():
    if a=='ctl': continue
    pairs=[k for k in d if k in ctl]
    c0=sum(ctl[k]['A_cpu']+ctl[k]['B_cpu'] for k in pairs); c1=sum(d[k]['A_cpu']+d[k]['B_cpu'] for k in pairs)
    same=sum(1 for k in pairs if ctl[k]['winner']==d[k]['winner'] and ctl[k]['round']==d[k]['round'])
    print(f"{a:7s} paired={len(pairs)} ctl {c0/3600:.1f}h arm {c1/3600:.1f}h ratio {c1/max(1,c0):.2f}  same outcome {same}/{len(pairs)}")
    for k in sorted(pairs,key=lambda k:-(ctl[k]['A_cpu']+ctl[k]['B_cpu'])):
        x=ctl[k];y=d[k]
        K=['own','fcmain','cf','resp']
        def comp(g): return '/'.join(f"{sum(g['c'][s][q] for s in 'AB'):.0f}" for q in K)
        print(f"   {k:22s} {x['A_cpu']+x['B_cpu']:6.0f} -> {y['A_cpu']+y['B_cpu']:6.0f}  [{comp(x)}] -> [{comp(y)}]  {x['winner']}{x['round']} -> {y['winner']}{y['round']}")
