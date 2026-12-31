import re,sys
MAX=15
def agg(v,known,now,worst):
    w=0;s=0
    for x,kn in zip(v,known):
        if kn: y = MAX+1 if x>MAX else x
        else: y = (MAX+1) if worst else now
        if y<=MAX: w+=1
        s+=y
    return (w,s)
def better(a,b): return a[0]>b[0] or (a[0]==b[0] and a[1]<b[1])
def parse(line):
    m=re.search(r'T(\d+) (\S+) (?:count|n)=(\d+) K=(\d+).*values=(\S+)',line)
    T=int(m.group(1)); n=int(m.group(3)); K=int(m.group(4)); vals=m.group(5)
    outcome='[blind-outcome]' in line
    rows=[list(map(int,r.split(','))) for r in vals.split(';')]
    if outcome:  # rows are per sample, columns per option
        rows=[[rows[k][i] for k in range(K)] for i in range(n)]
    return T,n,K,rows,outcome
def cand_major(T,n,K,rows):
    # existing PickOverSamples bound
    lead=None;cnt=0
    for r in range(n):
        v=rows[r]; known=[0]*K; cut=False
        for k in range(K):
            if v[k]<0: return None
            cnt+=1; known[k]=1
            if lead is not None and k+1<K and better(lead,agg(v,known,T,False)): cut=True;break
        if cut: continue
        a=agg(v,known,T,False)
        if lead is None or better(a,lead): lead=a
    return cnt
def cand_major_last(T,n,K,rows):
    lead=None;cnt=0
    for r in range(n):
        v=rows[r]; known=[0]*K; cut=False
        for k in range(K):
            if v[k]<0: return None
            cnt+=1; known[k]=1
            if lead is not None and k+1<K and better(lead,agg(v,known,T,False)): cut=True;break
            if lead is not None and r==n-1 and k+1<K and better(agg(v,known,T,True),lead): return cnt
        if cut: continue
        a=agg(v,known,T,False)
        if lead is None or better(a,lead): lead=a
    return cnt
def samp_major(T,n,K,rows):
    alive=list(range(n)); known=[0]*K; cnt=0
    for k in range(K):
        for i in alive:
            if rows[i][k]<0: return None
        cnt+=len(alive); known[k]=1
        if k+1==K: break
        alive2=[]
        for c in alive:
            bc=agg(rows[c],known,T,False)
            if any(d!=c and better(agg(rows[d],known,T,True),bc) for d in alive): continue
            alive2.append(c)
        alive=alive2
        if len(alive)==1: break
    return cnt
tot={'full':0,'cm':0,'cml':0,'sm':0}
for line in open(sys.argv[1]):
    T,n,K,rows,outc=parse(line)
    full=n*K
    cm=cand_major(T,n,K,rows); cml=cand_major_last(T,n,K,rows); sm=samp_major(T,n,K,rows)
    if cm is None or sm is None:
        print('skip(-1 in trace)',line[:60].strip()); continue
    print(f"{'OUT' if outc else 'DS '} n={n} full={full} cm={cm} cm+last={cml} sm={sm}  {line.split('values=')[1].strip()[:70]}")
    tot['full']+=full; tot['cm']+=cm; tot['cml']+=cml; tot['sm']+=sm
print(tot)
