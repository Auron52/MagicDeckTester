import json,sys
g=json.load(open(sys.argv[1]))
num={}
for n,l in g['cardNumbering'].items():
    for i in l: num[i]=n
for m in g['mulliganSequence']:
    print('MULL',m['attempt'],'kept' if m.get('kept') else '', [h['cardName'] for h in m['hand']], 'bottom:',[b['cardName'] for b in m.get('bottomed',[])])
for t in g['turns']:
    acts=[]
    for a in t.get('actions',[]):
        s=a.get('type','?')+':'+a.get('cardName',a.get('description','') or '')
        if 'detail' in a: s+='('+str(a['detail'])[:80]+')'
        acts.append(s)
    b=t.get('boardAfter',{})
    print('T%s %s'%(t['turn'],t['phase']), '; '.join(acts))
    if t['phase'] in ('END','MAIN_2','MAIN_1'):
        print('    hand:',[num.get(c,c) for c in b.get('hand',[])])
        print('    bf:',[x.get('cardName')+('*' if x.get('tapped') else '') for x in b.get('battlefield',[])])
print(g['result'])
