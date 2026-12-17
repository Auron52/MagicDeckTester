import sys,collections
hz=149
def load(p,excludeA):
    C=collections.Counter(); tot=0
    for l in open(p):
        k,v=l.rsplit(' ',1); fr=k.split(';'); v=int(v)
        if excludeA and any('manasolve::' in f and 'shadow::' not in f and 'play::On' not in f and 'AugmentGenerationOn' not in f and 'NativeManaTail' not in f and 'AugScope' not in f for f in fr): continue
        tot+=v
        for f in set(fr): C[f]+=v
    return C,tot
o,to=load(sys.argv[1],True); t,tt=load(sys.argv[2],True)
print('non-A samples: orig %.1fs trial %.1fs delta %.1fs'%(to/hz,tt/hz,(tt-to)/hz))
rows=sorted(((t[k]-o[k],k) for k in set(o)|set(t)),reverse=True)
for d,k in rows[:40]: print('  %+6.2fs  orig %7.2f trial %7.2f (%+.1f%%) %s'%(d/hz,o[k]/hz,t[k]/hz,100*d/max(1,o[k]),k[:110]))
