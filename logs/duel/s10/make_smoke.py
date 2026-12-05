import json, copy
S='/workspaces/MagicDeckTester/build/scratch/duel'
m=json.load(open(S+'/exp5/manifest.json')); byname={j['name']:j for j in m['jobs']}
out=[]
rc={'antilife':['e103_g18','e180_g05','e094_g15','e008_g01'],'creature_giving':['e151_g14','e080_g19','e170_g01','e008_g05'],
    'pd':['e068_g13','e117_g18','e148_g13','e097_g02']}
for deck,ps in rc.items():
    for p in ps:
        j=byname[f'R0__{deck}__{p}']
        for tag,extra in (('Da0',{'a_develop':'on','b_develop':'off','develop_alt':'off'}),('Da1',{'a_develop':'on','b_develop':'off','develop_alt':'on'})):
            k=copy.deepcopy(j); k['name']=f'{tag}__{deck}__{p}'; k['duel'].update(extra); k['duel']['log']=True; out.append(k)
L={'elementals':['e031_g08','e038_g01' if False else 'e071_g04','e148_g07','e154_g13','e013_g04'],'critter':['e004_g09','e095_g14','e170_g19'],'stompy':['e024_g11','e038_g01','e190_g11']}
for deck,ps in L.items():
    for p in ps:
        j=byname[f'RDW__{deck}__{p}']
        for tag,extra in (('W1',{'develop_alt':'on'}),('W1F',{'develop_alt':'on','a_land_free_first':'on'})):
            k=copy.deepcopy(j); k['name']=f'{tag}__{deck}__{p}'; k['duel'].update(extra); k['duel']['log']=True; out.append(k)
j=byname['RD__antilife__e008_g01']
for i in range(3):
    k=copy.deepcopy(j); k['name']=f'Rdup{i}__antilife__e008_g01'; k['duel']['develop_alt']='off'; out.append(k)
json.dump({'jobs':out},open(S+'/s10/smoke/manifest.json','w'),indent=0); print(len(out))
