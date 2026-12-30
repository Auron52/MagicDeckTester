import collections,lib,statistics as st,json
G8=lib.load('set8'); G9=lib.load('set9')
B=lib.B
m8={ (j['seed'],j['duel']['seed'],j['game_index']):j['name'] for j in json.load(open(B+'set8/manifest.json'))['jobs']}
pairs=[]
for j in json.load(open(B+'set9/manifest.json'))['jobs']:
    n=j['name']
    if not n.startswith('R13') or 'lzoff' in n or 's7seed' in n: continue
    o=m8.get((j['seed'],j['duel']['seed'],j['game_index']))
    if o in G8 and n in G9: pairs.append((o,n))
K=['own','fcmain','cf','resp']
print('paired games',len(pairs))
T8=sum(G8[a]['A_cpu']+G8[a]['B_cpu'] for a,b in pairs); T9=sum(G9[b]['A_cpu']+G9[b]['B_cpu'] for a,b in pairs)
print(f'total {T8/3600:.1f}h -> {T9/3600:.1f}h  x{T9/T8:.2f}')
# per pairing x side deck x component
D=collections.defaultdict(lambda:[collections.Counter(),collections.Counter()])
for a,b in pairs:
    for i,(G,j) in enumerate(((G8,a),(G9,b))):
        g=G[j]
        for s in 'AB':
            d=g['deck'][s]
            for k in K+['stage2','fresh_units','votes','rounds','decisions','turns']: D[(lib.pair(j),d)][i][k]+=g['c'][s][k]
            D[(lib.pair(j),'ALL')][i]['tot']+=g[s+'_cpu']
print('| pairing | side | own s8->s9 | fc main | cf | resp | stage-2 Munits | votes | compl. rounds |')
for key,(x,y) in sorted(D.items(),key=lambda kv:-(sum(kv[1][1][k] for k in K)-sum(kv[1][0][k] for k in K))):
    if key[1]=='ALL': continue
    print(f"| {key[0][0]}-{key[0][1]} | {key[1]} | "+' | '.join(f"{x[k]:.0f}->{y[k]:.0f}" for k in K)+f" | {x['stage2']/1e6:.0f}->{y['stage2']/1e6:.0f} | {x['votes']}->{y['votes']} | {x['rounds']}->{y['rounds']} |")
print()
for key,(x,y) in sorted(D.items(),key=lambda kv:-kv[1][1]['tot']):
    if key[1]!='ALL': continue
    print(key[0], f"{x['tot']:.0f}->{y['tot']:.0f}")
# per game
print()
for a,b in sorted(pairs,key=lambda p:-(G9[p[1]]['A_cpu']+G9[p[1]]['B_cpu'])):
    x=G8[a];y=G9[b]
    print(f"{b:32s} {x['A_cpu']+x['B_cpu']:7.0f} -> {y['A_cpu']+y['B_cpu']:7.0f}  rounds {x['round']}->{y['round']} winner {x['winner']}->{y['winner']}")
