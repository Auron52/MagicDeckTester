import sys,re,collections
sys.argv
lib=re.compile(r'^(\[unknown\]|operator new|operator delete|malloc|free|_int_|__mem|__strlen|std::|bool std::|void std::|auto std::|cfree|realloc|je_|_rjem|0x|__gnu_cxx|int std::|unsigned long std::|.*basic_string)')
root=sys.argv[2]; hz=149
C=collections.Counter(); C2=collections.Counter(); L=collections.Counter(); tot=0
for l in open(sys.argv[1]):
    k,v=l.rsplit(' ',1); fr=k.split(';'); v=int(v)
    idx=[i for i,f in enumerate(fr) if root in f]
    if not idx: continue
    i=idx[0]; tot+=v
    sub=fr[i+1:]
    child=next((f for f in sub if not lib.match(f)), fr[i]) if sub else fr[i]
    C[child]+=v
    own=next((f for f in reversed(fr) if not lib.match(f)),fr[-1]); C2[own]+=v
    L[fr[-1] if lib.match(fr[-1]) else 'self-nonlib']+=v
print('%s total %.2fs'%(root,tot/hz))
print('-- by first non-lib child'); [print('  %6.2fs %s'%(v/hz,k[:120])) for k,v in C.most_common(15)]
print('-- by owner (nearest non-lib to leaf)'); [print('  %6.2fs %s'%(v/hz,k[:120])) for k,v in C2.most_common(18)]
print('-- by leaf lib'); [print('  %6.2fs %s'%(v/hz,k[:120])) for k,v in L.most_common(10)]
