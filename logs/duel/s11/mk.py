import json,sys
S='/workspaces/MagicDeckTester/build/scratch/duel'
src=sys.argv[1]; out=sys.argv[2]; names=sys.argv[3].split(',')
m=json.load(open(src)); by={j['name']:j for j in m['jobs']}
jobs=[]
for i,n in enumerate(names):
    j=dict(by[n]); j['duel']=dict(j['duel'])
    if n in [x['name'] for x in jobs]: j['name']=n+'__dup%d'%i
    jobs.append(j)
json.dump({'jobs':jobs},open(out,'w'),indent=1)
