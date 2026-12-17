# stdin: perf script -F ip,sym,symoff output; emit file vaddr for leaf frames whose symbol starts with prefix
import sys,re,subprocess,collections
nmfile,binary,prefix,out=sys.argv[1:5]
addr={}
for l in open(nmfile):
    a,t,name=l.rstrip('\n').split(' ',2)
    addr.setdefault(name,int(a,16))
C=collections.Counter(); first=True
for line in sys.stdin:
    if not line.strip(): first=True; continue
    if first:
        first=False
        m=re.match(r'\s*[0-9a-f]+\s+(.*)\+0x([0-9a-f]+)$',line.rstrip())
        if m and m.group(1).startswith(prefix) and m.group(1) in addr:
            C[addr[m.group(1)]+int(m.group(2),16)]+=1
addrs=list(C)
res=subprocess.run(['addr2line','-e',binary,'-a','-i']+[hex(a) for a in addrs],capture_output=True,text=True).stdout.split('\n')
L=collections.Counter()
m={}
cur=None
for r in res:
    if r.startswith('0x'): cur=int(r,16); continue
    if cur is not None and cur not in m and 'TurnSolver.cpp' in r: m[cur]=r
for a,n in C.items(): L[m.get(a,'?').split(' (')[0].replace('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim/','')]+=n
with open(out,'w') as f:
    for k,v in L.most_common(): f.write('%d %s\n'%(v,k))
