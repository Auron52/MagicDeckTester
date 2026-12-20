import json,glob,sys
S='/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a-benefit'
O=S+'/replays'
gains={x[1]:x for x in json.load(open(S+'/gains.json'))}
def turns(arm,g):
    f=glob.glob(f'{O}/{arm}_{g}/*.json')
    if not f: return None,None
    d=json.load(open(f[0])); T={}
    for t in d['turns']:
        for a in t['actions']:
            ty=a.get('type')
            if ty in ('DRAW','ATTACK','REVEAL') : 
                if ty=='DRAW' and t['phase']=='DRAW': T.setdefault(t['turn'],[]).append('d:'+a.get('cardName',''))
                continue
            s={'PLAY_LAND':'L:','CAST_SPELL':'','ABILITY':'A:','DISCARD':'x:'}.get(ty,ty+':')+a.get('cardName','')
            if ty=='CAST_SPELL' and 'manaPaid' in a and ('X' in a['manaPaid'] or len(a['manaPaid'])>6): s+=a['manaPaid']
            if t['phase']=='MAIN_2': s='m2:'+s
            T.setdefault(t['turn'],[]).append(s)
    return T,d['result'].get('turn')
for g in [int(x) for x in sys.argv[1:]]:
    a,ra=turns('old',g); b,rb=turns('trial',g)
    print(f'## {gains[g][0]} {g} old T{ra} trial T{rb}')
    if a is None or b is None: print('missing'); continue
    div=None
    for t in range(1,9):
        if a.get(t)!=b.get(t): div=t; break
    for t in range(max(1,(div or 1)-1), (max(ra or 8, rb or 8))+1):
        def cz(L):
            out=[]
            for x in L or []:
                if out and out[-1][0]==x: out[-1][1]+=1
                else: out.append([x,1])
            return [x if n==1 else f'{x}x{n}' for x,n in out]
        a[t]=cz(a.get(t)); b[t]=cz(b.get(t))
        if a.get(t)==b.get(t): print(f' T{t} same: {", ".join(a.get(t,[]))}'); continue
        print(f' T{t} old : {", ".join(a.get(t,[]))}')
        print(f' T{t} A   : {", ".join(b.get(t,[]))}')
