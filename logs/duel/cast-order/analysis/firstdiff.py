import json,sys,glob,re
# firstdiff.py <dir> <opp__idx>...: first divergent step of CO_draft__X vs CO_generic__X (duel.json steps).
def key(s): return (s['actor'],s['kind'],re.sub(r'job=CO_[a-z]+__','job=',s.get('text','')),json.dumps(s.get('action'),sort_keys=True))
def fmt(s): return f"r{s['round']} {s['phase']} {s['actor']} {s['kind']}: {(s.get('text','') or json.dumps(s.get('action')))[:260]}"
D=sys.argv[1]
for x in sys.argv[2:]:
    f=json.load(open(glob.glob(f'{D}/out/trace/CO_draft__{x}_gi*_duel.json')[0]))
    b=json.load(open(glob.glob(f'{D}/out/trace/CO_generic__{x}_gi*_duel.json')[0]))
    fs,bs=f['steps'],b['steps']; n=min(len(fs),len(bs)); i=0
    while i<n and key(fs[i])==key(bs[i]): i+=1
    print(f'===== {x}: draft {f["result"]} vs generic {b["result"]}: first diff at step {i}/{len(fs)},{len(bs)}')
    for k in range(max(0,i-3),i): print('   SAME',fmt(fs[k]))
    for k in range(i,min(i+4,len(fs))): print('   DRFT',fmt(fs[k]))
    for k in range(i,min(i+4,len(bs))): print('   GEN ',fmt(bs[k]))
