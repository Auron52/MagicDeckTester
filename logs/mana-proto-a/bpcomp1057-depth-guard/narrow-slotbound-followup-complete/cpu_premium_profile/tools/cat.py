import sys,re,collections
sys.path.insert(0,'/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-premium-profile/tools')
def load(p):
    d=collections.Counter()
    for l in open(p,errors='replace'):
        m=re.match(r'\s*(\d+)\s+\[[.k]\]\s+(.*)$',l)
        if m: d[m.group(2).strip()]+=int(m.group(1))
    return d
o=load(sys.argv[1]); t=load(sys.argv[2])
lib=re.compile(r'^(operator new|operator delete|malloc|free|_int_|__mem|std::_Hash_bytes|std::__cxx11::basic_string|bool std::operator==<char|cfree|realloc|__strlen|_Znwm|std::_Hashtable<std::__cxx11::basic_string|0x0)')
def catg(k):
    if 'manasolve::' in k or 'manaoracle::' in k: return 'A-solver (manasolve/manaoracle)'
    if lib.match(k): return 'alloc/string/hash/libc'
    if k.startswith('[k]') or 'kernel' in k: return 'kernel'
    return 'engine'
C=collections.Counter(); Co=collections.Counter(); Ct=collections.Counter()
for k in set(o)|set(t):
    c=catg(k); C[c]+=t[k]-o[k]; Co[c]+=o[k]; Ct[c]+=t[k]
ex=sum(t.values())-sum(o.values())
for c in C: print('%-36s orig %8.2fs trial %8.2fs delta %7.2fs (%5.1f%% of excess, %+.1f%% of category)'%(c,Co[c]/1e9,Ct[c]/1e9,C[c]/1e9,100*C[c]/ex,100*C[c]/max(1,Co[c])))
# engine-only symbols with zero in orig
z=sum(t[k] for k in t if o[k]==0 and catg(k)=='engine')
print('engine symbols absent in orig: %.2fs'%(z/1e9))
for k in sorted((k for k in t if o[k]==0 and catg(k)=='engine'),key=lambda k:-t[k])[:15]: print('   %.3f %s'%(t[k]/1e9,k[:140]))
