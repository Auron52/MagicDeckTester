# usage: pdiff.py orig.txt trial.txt [N]   (inputs: perf report --stdio --no-children --sort sym -F period,sym -g none)
import sys,re,collections
def load(p):
    d=collections.Counter()
    for l in open(p,errors='replace'):
        m=re.match(r'\s*(\d+)\s+\[\.\]\s+(.*)$',l) or re.match(r'\s*(\d+)\s+\[k\]\s+(.*)$',l)
        if m: d[m.group(2).strip()]+=int(m.group(1))
    return d
o=load(sys.argv[1]); t=load(sys.argv[2]); N=int(sys.argv[3]) if len(sys.argv)>3 else 50
To=sum(o.values()); Tt=sum(t.values()); ex=Tt-To
print('orig total %.3fs trial total %.3fs ratio %.4f excess %.3fs'%(To/1e9,Tt/1e9,Tt/To,ex/1e9))
rows=sorted(((t[k]-o[k],k) for k in set(o)|set(t)),reverse=True)
print('%9s %7s %9s %9s  %s'%('delta_s','%exc','orig_s','trial_s','symbol'))
for dlt,k in rows[:N]: print('%9.3f %6.1f%% %9.3f %9.3f  %s'%(dlt/1e9,100*dlt/ex,o[k]/1e9,t[k]/1e9,k[:150]))
print('... most negative:')
for dlt,k in rows[-12:]: print('%9.3f %6.1f%% %9.3f %9.3f  %s'%(dlt/1e9,100*dlt/ex,o[k]/1e9,t[k]/1e9,k[:150]))
