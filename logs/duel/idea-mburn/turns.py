import re,sys,collections
pat=re.compile(r'\[duel-turn\] job=(\S+) gi=(\d+) round=(\d+) side=(\w) .*?cpu_ms=(\d+) dev_ms=(\d+)')
def load(p,filt):
    d={}
    for l in open(p,errors='replace'):
        m=pat.search(l)
        if not m: continue
        job=m.group(1)
        if not re.search(filt,job): continue
        key=(re.sub(r'^(S8|R13)__','',job),int(m.group(3)),m.group(4))
        d[key]=(int(m.group(5)),int(m.group(6)),job)
    return d
a=load(sys.argv[1],sys.argv[3]); b=load(sys.argv[2],sys.argv[3])
keys=sorted(set(a)|set(b))
tot=collections.defaultdict(lambda:[0,0,0,0])
for k in keys:
    x=a.get(k,(0,0,'-')); y=b.get(k,(0,0,'-'))
    print(k, 'set8 cpu=%7.0f dev=%7.0f | set9 cpu=%7.0f dev=%7.0f  %s %s'%(x[0]/1e3,x[1]/1e3,y[0]/1e3,y[1]/1e3,x[2],y[2]))
    t=tot[(k[0],k[2])]; t[0]+=x[0];t[1]+=x[1];t[2]+=y[0];t[3]+=y[1]
for k,v in sorted(tot.items()): print('TOTAL',k,'set8 cpu %.0f dev %.0f | set9 cpu %.0f dev %.0f'%tuple(z/1e3 for z in v))
