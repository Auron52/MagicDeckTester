import sys,collections,lib
run=sys.argv[1]
G={j:g for j,g in lib.load(run).items() if 'lzoff' not in j and 's7seed' not in j}
D=collections.defaultdict(collections.Counter); rows=[]
for j,g in G.items():
    for s in 'AB':
        d=g['deck'][s]; c=g['c'][s]
        D[d]['own']+=c['own']; D[d]['fu']+=c.get('fresh_units',0); D[d]['fcpu']+=c.get('fresh_cpu',0)
    for seed,t,x in g['nk']:
        s=g['seedside'].get(seed); 
        if not s: continue
        d=g['deck'][s]; e=int(x['extra_units']); cands=int(x['cands']); r=int(x['rounds'])
        D[d]['dec']+=1; D[d]['s2']+=e
        if cands>1: D[d]['votes']+=1
        if r>0: D[d]['s2_round']+=e; D[d]['vr']+=1
        if int(x['rescored'])>0: D[d]['s2_resc']+=e; D[d]['vresc']+=1
        if int(x['bound'])>0: D[d]['vbound']+=1
        D[d]['agree8']+= x['agree0']=='8'
        rows.append((e,j,s,d,t,cands,r,x['agree0'],x['rescored'],x['bound'],x['changed']))
print('| deck | decisions | all-8-agree | votes | votes w/ compl. round | w/ rescore | own CPU h | own Munits | us/unit | stage-2 share of units | stage-2 units in votes with a round | in votes with a rescore |')
for d,v in sorted(D.items(),key=lambda kv:-kv[1]['own']):
    print(f"| {d} | {v['dec']} | {v['agree8']} | {v['votes']} | {v['vr']} | {v['vresc']} | {v['own']/3600:.1f} | {v['fu']/1e6:.0f} | {1e6*v['fcpu']/max(1,v['fu']):.0f} | {100*v['s2']/max(1,v['fu']):.0f}% | {100*v['s2_round']/max(1,v['s2']):.0f}% | {100*v['s2_resc']/max(1,v['s2']):.0f}% |")
rows.sort(reverse=True)
print('total stage2',sum(r[0] for r in rows)/1e6,'M; top 20:')
for r in rows[:20]: print(f"{r[0]/1e6:6.1f}M {r[1]} {r[2]}={r[3]} T{r[4]} cands={r[5]} rounds={r[6]} agree0={r[7]} resc={r[8]} bound={r[9]} changed={r[10]}")
top=sum(r[0] for r in rows[:int(len(rows)*0.05)]); print('top 5% of decisions hold',100*top/sum(r[0] for r in rows),'% of stage-2 units')
