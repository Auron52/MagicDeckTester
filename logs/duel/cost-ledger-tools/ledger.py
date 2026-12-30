import sys,collections,statistics as st, lib
run=sys.argv[1]; filt=sys.argv[2] if len(sys.argv)>2 else ''
G={j:g for j,g in lib.load(run).items() if j.startswith(filt) and 'lzoff' not in j and 's7seed' not in j}
tot=sum(g['A_cpu']+g['B_cpu'] for g in G.values())
K=['own','fcmain','cf','resp','other']
print(f'== {run} {filt} games={len(G)} total CPU-h={tot/3600:.1f}')
allc=collections.Counter()
for g in G.values():
    for s in 'AB':
        for k in K: allc[k]+=g['c'][s][k]
        allc['stage2u']+=g['c'][s]['stage2']; allc['freshu']+=g['c'][s].get('fresh_units',0)
print('components:', ' '.join(f"{k}={allc[k]/3600:.1f}h({100*allc[k]/tot:.1f}%)" for k in K), f"stage2 share of own units={100*allc['stage2u']/max(1,allc['freshu']):.0f}%")
# per pairing
P=collections.defaultdict(list)
for j,g in G.items(): P[lib.pair(j)].append(g)
print('| pairing | n | total h | share | median s | mean s | max s |')
rows=[]
for p,gs in P.items():
    c=[g['A_cpu']+g['B_cpu'] for g in gs]
    rows.append((sum(c),p,len(gs),st.median(c),st.mean(c),max(c)))
for r in sorted(rows,reverse=True): print(f'| {r[1][0]}-{r[1][1]} | {r[2]} | {r[0]/3600:.1f} | {100*r[0]/tot:.1f}% | {r[3]:.0f} | {r[4]:.0f} | {r[5]:.0f} |')
# per pairing x side deck
print('\n| pairing | side deck | own | fc main (of opp) | cf (of opp) | resp windows | other | total | stage2 share of own units |')
D=collections.defaultdict(collections.Counter)
for j,g in G.items():
    for s in 'AB':
        d=g['deck'][s]; o=g['deck']['B' if s=='A' else 'A']
        for k in K: D[(lib.pair(j),d)][k]+=g['c'][s][k]
        D[(lib.pair(j),d)]['s2']+=g['c'][s]['stage2']; D[(lib.pair(j),d)]['fu']+=g['c'][s].get('fresh_units',0)
rows=sorted(D.items(),key=lambda kv:-sum(kv[1][k] for k in K))
for (p,d),v in rows:
    t=sum(v[k] for k in K)
    print(f"| {p[0]}-{p[1]} | {d} | "+' | '.join(f"{v[k]/3600:.2f}h" for k in K)+f" | {t/3600:.2f}h ({100*t/tot:.1f}%) | {100*v['s2']/max(1,v['fu']):.0f}% |")
