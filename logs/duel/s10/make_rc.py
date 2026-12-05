import json, copy, sys
S='/workspaces/MagicDeckTester/build/scratch/duel'
m=json.load(open(S+'/exp5/manifest.json')); jobs=m['jobs']
want={'antilife':['e103_g18','e180_g05','e094_g15','e008_g01'],
      'creature_giving':['e151_g14','e080_g19','e170_g01','e008_g05'],
      'pd':['e068_g13','e117_g18','e148_g13','e097_g02']}
out=[]
for j in jobs:
    arm,deck,pair=j['name'].split('__')
    if arm!='R0' or pair not in want.get(deck,[]): continue
    for tag,extra in (('R0',{}),('RD',{'develop':'on'}),('RDa',{'a_develop':'on','b_develop':'off'}),('RDb',{'a_develop':'off','b_develop':'on'})):
        k=copy.deepcopy(j); k['name']=f'{tag}__{deck}__{pair}'; k['duel'].update(extra); k['duel']['log']=True
        out.append(k)
json.dump({'jobs':out},open(S+'/s10/rc/manifest.json','w'),indent=0); print(len(out))
