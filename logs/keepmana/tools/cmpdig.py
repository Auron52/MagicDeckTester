import re,sys
def load(p):
    d={}
    for l in open(p):
        m=re.match(r'^(\S+): played=\S+ avg=(\S+) digest=(\S+)',l)
        if m: d[m.group(1)]=(m.group(2),m.group(3))
    return d
a=load(sys.argv[1]); b=load(sys.argv[2])
same=sum(1 for k in b if k in a and a[k]==b[k]); diff=[k for k in b if k in a and a[k]!=b[k]]
print('compared',len([k for k in b if k in a]),'same',same,'diff',len(diff))
for k in diff: print(' ',k,a[k],'->',b[k])
