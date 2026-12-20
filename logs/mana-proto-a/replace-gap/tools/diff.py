import sys,re
def load(p):
    d={}
    for l in open(p):
        if l.startswith('#'): continue
        m=re.match(r'\s*(\d+)\s+(\S+)\s+(\S+)\s+(.*)',l)
        if m: d[m.group(2)]=(int(m.group(1)),m.group(4))
    return d
b=load(sys.argv[1]); a=load(sys.argv[2])
new={k:v for k,v in a.items() if k not in b}
from collections import Counter
c=Counter()
for k,(n,defs) in new.items():
    for d in defs.split('; '):
        f,r=d.rsplit(':',1); x,y=map(int,r.split('-')); c[f]+=y-x+1
print(len(new),'functions', sum(c.values()),'lines', dict(c))
if len(sys.argv)>3:
    for k,(n,defs) in sorted(new.items(), key=lambda kv:-kv[1][0]): print('%6d %s %s'%(n,k,defs[:120]))
