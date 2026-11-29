import sys,re
def load(p):
    d={}
    for l in open(p):
        m=re.match(r'(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=\d+ units=(\d+)',l)
        if m: d[m.group(1)]=m.groups()[1:]
    return d
a,b=load(sys.argv[1]),load(sys.argv[2])
miss=sorted(set(a)^set(b)); dig=[k for k in a if k in b and a[k][:3]!=b[k][:3]]; un=[(k,a[k][3],b[k][3]) for k in a if k in b and a[k][3]!=b[k][3]]
print(f"{sys.argv[1].split('/')[-1]} vs {sys.argv[2].split('/')[-1]}: jobs {len(a)}/{len(b)} games {sum(int(v[0]) for v in a.values())} missing {len(miss)} digest/avg diffs {len(dig)} units diffs {len(un)}", dig[:5], un[:5])
