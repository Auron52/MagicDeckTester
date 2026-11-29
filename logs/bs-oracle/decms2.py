import re,sys
def load(f):
    d={};occ={}
    for l in open(f,errors='replace'):
        if not l.startswith('[mana-oracle] DECISION-COST'): continue
        m=re.search(r'job=(\S+) gi=\d+ (T\d+ m\d)',l)
        k=(m.group(1),m.group(2)); occ[k]=occ.get(k,0)+1; k=k+(occ[k],)
        g=lambda p: int(re.search(p,l).group(1)) if re.search(p,l) else -1
        d[k]=dict(ms=g(r' ms=(\d+)'),pr=g(r'priced_ms=(\d+)'),ap=g(r'applies=(\d+)'),cpu=g(r'cpu_ms=(\d+)'),
                  fr=g(r'fronts=(\d+)'),pa=g(r'pareto=(\d+)'),der=g(r'derives=(\d+)'),tb=g(r'tables=(\d+)'),cap=' BUDGET-SPENT' in l,line=l)
    return d
a,b=load(sys.argv[1]),load(sys.argv[2])
for k in a:
    if k in b:
        x,y=a[k],b[k]
        print('%-6s #%d ms %7d -> %7d pr %6d->%6d ap %8d->%8d cpu %d->%d der %d fr %d pa %d tb %d'%(k[1],k[2],x['ms'],y['ms'],x['pr'],y['pr'],x['ap'],y['ap'],x['cpu'],y['cpu'],y['der'],y['fr'],y['pa'],y['tb']))
