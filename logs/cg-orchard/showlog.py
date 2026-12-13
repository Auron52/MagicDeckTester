#!/usr/bin/env python3
import json,sys,glob,os
p=sys.argv[1]
if os.path.isdir(p): p=sorted(glob.glob(p+'/*.json'))[0]
d=json.load(open(p))
print('result',d.get('result'))
for t in d['turns']:
    acts=[]
    for a in t.get('actions',[]):
        s=a.get('type','?')
        if 'cardName' in a: s+=':'+a['cardName']
        for k in ('target','detail','note','text','mana','choice'):
            if k in a: s+=f'[{k}={a[k]}]'
        acts.append(s)
    b=t.get('boardAfter',{})
    ob=[x['cardName'] for x in b.get('opponentBattlefield',[]) if not x.get('isLand')]
    me=[x['cardName']+('*' if x.get('tapped') else '') for x in b.get('battlefield',[])]
    print(f"T{t['turn']} {t['phase']:<8} oppLife={b.get('opponentLife')} oppCre={len(ob)} | "+' ; '.join(acts))
    if '-b' in sys.argv: print('      me:',', '.join(me)); print('      opp:',', '.join(ob))
