import sys,re,collections
lib=re.compile(r'^(\[unknown\]|operator new|operator delete|malloc|free|_int_|__mem|__strlen|std::|bool std::|void std::|auto std::|cfree|realloc|je_|_rjem|0x|__gnu_cxx|int std::|unsigned long std::|.*basic_string)')
def load(p):
    S=[]
    for l in open(p):
        k,v=l.rsplit(' ',1); S.append((k.split(';'),int(v)))
    return S
def owner(fr):
    for f in reversed(fr):
        if not lib.match(f): return f
    return fr[-1]
def analyze(S):
    own=collections.Counter(); ainc=collections.Counter(); aentry=collections.Counter(); tot=0
    for fr,n in S:
        tot+=n; own[owner(fr)]+=n
        idx=[i for i,f in enumerate(fr) if 'manasolve::' in f and 'shadow::SubsetSite' not in f]
        if idx:
            i=idx[0]  # outermost
            caller=next((fr[j] for j in range(i-1,-1,-1) if not lib.match(fr[j])),'?')
            ainc[fr[i]]+=n; aentry[(caller,fr[i])]+=n
    return tot,own,ainc,aentry
o=analyze(load(sys.argv[1])); t=analyze(load(sys.argv[2]))
hz=float(sys.argv[3]) if len(sys.argv)>3 else 149
s=lambda n:n/hz
ex=t[0]-o[0]
print('samples orig %d trial %d ratio %.4f excess %.1fs'%(o[0],t[0],t[0]/o[0],s(ex)))
print('\n== A-inclusive (outermost manasolve frame): trial %.1fs orig %.1fs'%(s(sum(t[2].values())),s(sum(o[2].values()))))
for k,v in t[2].most_common(20): print('  %7.2fs %5.1f%%exc  (orig %.2fs) %s'%(s(v),100*(v-o[2][k])/ex,s(o[2][k]),k[:110]))
print('\n== A entry (engine caller -> outermost manasolve)')
for (c,k),v in t[3].most_common(25): print('  %7.2fs %5.1f%%exc  %s  ->  %s'%(s(v),100*v/ex,c[:80],k[:80]))
print('\n== owner (libs folded into nearest non-lib caller) delta')
rows=sorted(((t[1][k]-o[1][k],k) for k in set(t[1])|set(o[1])),reverse=True)
for d,k in rows[:45]: print('  %+7.2fs %5.1f%%exc  orig %7.2fs trial %7.2fs  %s'%(s(d),100*d/ex,s(o[1][k]),s(t[1][k]),k[:120]))
print('  ... most negative')
for d,k in rows[-8:]: print('  %+7.2fs %5.1f%%exc  orig %7.2fs trial %7.2fs  %s'%(s(d),100*d/ex,s(o[1][k]),s(t[1][k]),k[:120]))
