import sys,re
cur=None; out=[]
for line in open(sys.argv[1],errors='replace'):
    m=re.search(r'TEST CASE:\s+(.*)',line)
    if m: cur=m.group(1).strip(); continue
    if re.search(r'(ERROR|FATAL ERROR):',line) and cur and cur not in out: out.append(cur)
print("\n".join(out))
