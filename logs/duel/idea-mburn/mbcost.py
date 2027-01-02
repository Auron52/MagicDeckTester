import re,sys,collections
pat=re.compile(r'\[duel-turn\] job=(\S+) gi=\d+ round=(\d+) side=(\w) .*?cpu_ms=(\d+) dev_ms=(\d+)')
agg=collections.defaultdict(lambda:[0,0,0,0]); top=[]
for l in open(sys.argv[1],errors='replace'):
    m=pat.search(l)
    if not m: continue
    job=m.group(1); p=job.split('__')
    if not job.startswith('S11__') or 'MBurn' not in p[1:3]: continue
    side=m.group(3); deck=p[1] if side=='A' else p[2]; opp=p[2] if side=='A' else p[1]
    cpu=int(m.group(4)); dev=int(m.group(5))
    a=agg[(deck,opp)]; a[0]+=cpu; a[1]+=dev; a[2]+=1
    if deck=='MBurn': top.append((cpu,dev,job,m.group(2)))
for k,v in sorted(agg.items()): print('%-8s vs %-8s turns=%3d cpu=%7.0fs dev(forecast)=%7.0fs (%2.0f%%) own+win=%7.0fs'%(k[0],k[1],v[2],v[0]/1e3,v[1]/1e3,100*v[1]/max(v[0],1),(v[0]-v[1])/1e3))
top.sort(reverse=True)
for t in top[:10]: print('MBurn turn',t[2],'r'+t[3],'cpu %.0f s dev %.0f s'%(t[0]/1e3,t[1]/1e3))
