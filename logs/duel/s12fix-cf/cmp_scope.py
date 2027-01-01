import re,sys
def load(p):
    order={}; mains={}; sets={}
    for l in open(p,errors='replace'):
        if not l.startswith('[duel-cf]'): continue
        fc=re.search(r'fc=(0x[0-9a-f]+)',l).group(1)
        u=int(re.search(r'units=(\d+)',l).group(1)); sig=re.search(r'sig=([0-9a-f]+)',l).group(1)
        if l.startswith('[duel-cf] main'):
            order.setdefault(fc,len(order)); mains[order[fc]]=(u,sig)
        else:
            w=order.get(fc,-1); k=re.search(r'set=(\S+),',l).group(1); sets[(w,k)]=(u,sig)
    return mains,sets
a=load(sys.argv[1]); b=load(sys.argv[2])
print("world main: default(units,sig) | scoped(units,sig)")
sm=0
for w in sorted(set(a[0])|set(b[0])):
    x=a[0].get(w); y=b[0].get(w); same=x and y and x[1]==y[1]; sm+=bool(same)
    print(w,x,y,'SAME' if same else 'DIFF')
ks=set(a[1])&set(b[1]); ss=sum(a[1][k][1]==b[1][k][1] for k in ks)
ua=sum(a[1][k][0] for k in ks); ub=sum(b[1][k][0] for k in ks)
print(f"main sig same {sm}/{len(set(a[0])|set(b[0]))}; sets default={len(a[1])} scoped={len(b[1])} common={len(ks)} sig-same={ss} units common default={ua} scoped={ub}")
print("units all sets default",sum(v[0] for v in a[1].values()),"scoped",sum(v[0] for v in b[1].values()))
