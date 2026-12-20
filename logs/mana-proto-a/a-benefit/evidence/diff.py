import json,glob,sys
S='/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a-benefit'
O=S+'/replays'
gains={x[1]:x for x in json.load(open(S+'/gains.json'))}
def load(arm,g):
    f=glob.glob(f'{O}/{arm}_{g}/*.json')
    if not f: return None,None,None
    d=json.load(open(f[0]))
    out=[];boards={}
    for t in d['turns']:
        for a in t['actions']:
            s=a.get('type','?')+' '+str(a.get('cardName',''))
            if 'manaPaid' in a: s+=' '+a['manaPaid']
            if 'damage' in a: s+=f" dmg={a['damage']} opp={a['oppLife']}"
            out.append((t['turn'],t['phase'],s))
        boards[(t['turn'],t['phase'])]=t.get('boardAfter',{})
    return out,d['result'],d
def names(d,ids):
    m={}
    for t in d['turns']:
        for a in t['actions']:
            if 'card' in a: m[a['card']]=a['cardName']
    for ms in d['mulliganSequence']:
        for c in ms['hand']: m[c['card']]=c['cardName']
    return [m.get(i if isinstance(i,int) else i.get('card'), str(i) if isinstance(i,int) else i.get('cardName')) for i in ids]
for g in ([int(x) for x in sys.argv[1:]] or sorted(gains)):
    deck,_,ot,tt=gains[g][:4]
    a,ra,da=load('old',g); b,rb,db=load('trial',g)
    print(f'=== {deck} {g} batch old={ot} trial={tt} | replay old={ra and ra.get("turn")} trial={rb and rb.get("turn")}')
    if a is None or b is None: print('  missing'); continue
    i=0
    while i<min(len(a),len(b)) and a[i]==b[i]: i+=1
    turn=(a[i] if i<len(a) else b[i])[0]
    # board before divergence: boardAfter of previous turn's last phase
    prev=None
    for t in da['turns']:
        if t['turn']<turn or (t['turn']==turn and t['phase']=='DRAW'): prev=t
    if prev:
        bd=prev['boardAfter']
        print('  hand:',names(da,bd.get('hand',[])))
        print('  bf  :',[x.get('cardName')+('(T)' if x.get('tapped') else '') for x in bd.get('battlefield',[]) ])
    for x in a[max(0,i-3):i]: print('  same ',x)
    print('  --- old');   [print('    ',x) for x in a[i:i+18]]
    print('  --- trial'); [print('    ',x) for x in b[i:i+18]]
