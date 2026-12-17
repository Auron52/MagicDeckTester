# perf script stdin -> folded stacks file (root;...;leaf count), symbols simplified
import sys,re
out=open(sys.argv[1],'w')
from collections import Counter
C=Counter()
stack=[];
def simp(s):
    s=re.sub(r'\(anonymous namespace\)::','',s)
    s=re.sub(r'\+0x[0-9a-f]+$','',s)
    # strip args
    depth=0;r=''
    for ch in s:
        if ch=='(':
            if depth==0 and not r.endswith('operator'): r+='('; 
            depth+=1; continue
        if ch==')':
            depth-=1; 
            if depth==0: r+=')'
            continue
        if depth==0: r+=ch
    r=re.sub(r'<[^<>]*>','',r); r=re.sub(r'<[^<>]*>','',r); r=re.sub(r'<[^<>]*>','',r)
    return r.replace(';',',')[:160]
for line in sys.stdin:
    line=line.rstrip('\n')
    if not line:
        if stack: C[';'.join(reversed(stack))]+=1
        stack=[]; continue
    if line[0] in ' \t':
        m=re.match(r'\s+[0-9a-f]+\s+(.*)$',line)
        if m: stack.append(simp(m.group(1)))
    else:
        stack=[]
if stack: C[';'.join(reversed(stack))]+=1
for k,v in C.items(): out.write('%s %d\n'%(k,v))
