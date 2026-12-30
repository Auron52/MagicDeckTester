import sys,collections,lib,re
run=sys.argv[1]
G={j:g for j,g in lib.load(run).items() if 'lzoff' not in j and 's7seed' not in j}
tot=sum(g['A_cpu']+g['B_cpu'] for g in G.values())
F=collections.defaultdict(collections.Counter)
for j,g in G.items():
    for s in 'AB':
        X=g['deck'][s]; Y=g['deck']['B' if s=='A' else 'A']
        F[(X,Y)]['main']+=g['c'][s]['fcmain']; F[(X,Y)]['cf']+=g['c'][s]['cf']; F[(X,Y)]['turns']+=g['c'][s]['turns']
print('| payer -> subject | total h | share | main h | cf h (share of row) |')
for k,v in sorted(F.items(),key=lambda kv:-(kv[1]['main']+kv[1]['cf']))[:12]:
    t=v['main']+v['cf']; print(f"| {k[0]} -> {k[1]} | {t/3600:.2f} | {100*t/tot:.1f}% | {v['main']/3600:.2f} | {v['cf']/3600:.2f} ({100*v['cf']/max(1,t):.0f}%) |")
# turns where own search < 2s : forecast cost carried
small=collections.Counter()
for l in open(lib.B+run+'/batch.err',errors='replace'):
    if l.startswith('[duel-turn]') and 'cpu_ms=' in l:
        d=lib.kv(l)
        if d['job'] not in G: continue
        c=int(d['cpu_ms']);dv=int(d['dev_ms'])
        if c-dv<2000: small['n']+=1; small['dev']+=dv
        small['all']+=1
print('half-turns with own search <2 s:',small['n'],'of',small['all'],'carrying forecast CPU h',small['dev']/3.6e6)
