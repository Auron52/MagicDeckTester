import re,collections
B='/workspaces/MagicDeckTester/build/scratch/duel/'
def kv(l): return dict(re.findall(r'(\w+)=(\S+)',l))
def load(run):
    """per job: cpu (batch.out), winner, round, per side comps (own,fcmain,cf,resp,other), nck stats"""
    G={}
    for l in open(B+run+'/batch.out',errors='replace'):
        if l.startswith('=== bigq'): pass
        m=re.match(r'(\S+): played=1 avg=(\S+) .*ms=(\d+) .*cpu=(\d+)',l)
        if m: G.setdefault(m[1],{})['cpu']=int(m[4])/1000; G[m[1]]['wall']=int(m[3])/1000
    seeds={}
    lines=open(B+run+'/batch.err',errors='replace').read().splitlines()
    # last attempt wins
    idx=[i for i,l in enumerate(lines) if l.startswith('=== bigq')]
    main={}; T=collections.defaultdict(list); NK=collections.defaultdict(list); COST={}; GW={}; FOV={}
    for l in lines:
        if l.startswith('[duel] job='):
            d=kv(l); j=d['job']
            if j not in G: continue
            G[j].update(winner=d['winner'],round=int(d['round']),A_cpu=int(d['a_cpu_ms'])/1000,B_cpu=int(d['b_cpu_ms'])/1000,units=int(d['units']))
            seeds[(j,d['a_seed'])]='A'; seeds[(j,d['b_seed'])]='B'
        elif l.startswith('[duel-dev]') and 'cpu_ms=' in l:
            d=kv(l); main[(d['job'],int(d['round']),d['by'])]=int(d['cpu_ms'])/1000
        elif l.startswith('[duel-turn]') and 'cpu_ms=' in l:
            d=kv(l); T[d['job']].append((int(d['round']),d['side'],int(d['cpu_ms'])/1000,int(d['dev_ms'])/1000,int(d['opp_cpu_ms'])/1000,int(d.get('fc_read','-1')),int(d.get('fc_made','-1'))))
        elif l.startswith('[nc-k] seed='):
            d=kv(l); t=int(re.search(r' T(\d+) ',l)[1]); NK[d['job']].append((d['seed'],t,d))
        elif l.startswith('[duel-cost]'):
            d=kv(l); COST[(d['job'],d['side'])]=d
        elif l.startswith('[duel-gw]'):
            d=kv(l); GW[(d['job'],d['side'])]=int(d['cpu_ms'])/1000
        elif l.startswith('[duel-fov]'):
            d=kv(l); FOV[(d['job'],d['side'])]=int(d['cpu_ms'])/1000
    for j,g in G.items():
        if 'A_cpu' not in g: continue
        p=j.split('__'); i=2 if p[0]=='AB' else 1
        g['deck']={'A':p[i],'B':p[i+1]}
        c={s:collections.Counter() for s in 'AB'}
        for r,s,cpu,dv,o,fr,fm in T[j]:
            o_=('B' if s=='A' else 'A')
            m=min(main.get((j,r,s),0),dv)
            c[s]['own']+=cpu-dv; c[s]['fcmain']+=m; c[s]['cf']+=dv-m; c[o_]['resp']+=o
            c[s]['turns']+=1
        for s in 'AB':
            cost=COST.get((j,s),{})
            if cost:
                n,u,cms=map(int,cost['fresh'].split('/')); c[s]['fresh_cpu']=cms/1000; c[s]['fresh_units']=u; c[s]['fresh_n']=n
            c[s]['gw']=GW.get((j,s),0); c[s]['fov']=FOV.get((j,s),0)
            c[s]['other']=g[s+'_cpu']-c[s]['own']-c[s]['fcmain']-c[s]['cf']-c[s]['resp']
            c[s]['stage2']=0; c[s]['votes']=0; c[s]['rounds']=0; c[s]['decisions']=0;c[s]['bigvote']=0
        for seed,t,d in NK[j]:
            s=seeds.get((j,seed))
            if not s: continue
            c[s]['decisions']+=1; c[s]['stage2']+=int(d['extra_units'])
            if int(d['cands'])>1: c[s]['votes']+=1
            c[s]['rounds']+=int(d['rounds'])
        g['c']=c; g['nk']=NK[j]; g['seedside']={k[1]:v for k,v in seeds.items() if k[0]==j}
    return {j:g for j,g in G.items() if 'c' in g}
def pair(j):
    p=j.split('__'); i=2 if p[0]=='AB' else 1
    return tuple(sorted(p[i:i+2]))
