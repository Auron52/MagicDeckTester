import json,sys,glob
# firstdiff.py <dir with out/trace> <arm> <opp__idx>...: first divergent step of LD_<arm>__X vs LD_ctl__X (duel.json steps).
import re
def key(s): return (s['actor'],s['kind'],re.sub(r'job=LD_[a-z0-9]+__','job=',s.get('text','')),json.dumps(s.get('action'),sort_keys=True))
def fmt(s): return f"r{s['round']} {s['phase']} {s['actor']} {s['kind']}: {(s.get('text','') or json.dumps(s.get('action')))[:200]}"
D,arm=sys.argv[1],sys.argv[2]
for x in sys.argv[3:]:
    f=json.load(open(glob.glob(f'{D}/out/trace/LD_{arm}__{x}_gi*_duel.json')[0]))
    b=json.load(open(glob.glob(f'{D}/out/trace/LD_ctl__{x}_gi*_duel.json')[0]))
    fs,bs=f['steps'],b['steps']; n=min(len(fs),len(bs)); i=0
    while i<n and key(fs[i])==key(bs[i]): i+=1
    print(f'===== {x}: {arm} {f["result"]} vs ctl {b["result"]}: first diff at step {i}/{len(fs)},{len(bs)}' + (' (identical)' if i==n and len(fs)==len(bs) else ''))
    for k in range(max(0,i-4),i): print('   SAME',fmt(fs[k]))
    for k in range(i,min(i+5,len(fs))): print('   '+arm.upper().ljust(4),fmt(fs[k]))
    for k in range(i,min(i+5,len(bs))): print('   CTL ',fmt(bs[k]))
