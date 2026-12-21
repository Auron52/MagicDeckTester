import json,glob,sys,re,collections
# grovepair.py <dir>: per deal, count A mains with Sterling Grove cast AND sacrificed in the same main; paired outcomes
D=sys.argv[1]; res={}
for f in glob.glob(f'{D}/out/trace/CO_*_duel.json'):
    arm,opp,i=re.search(r'CO_(\w+?)__(\w+?)__(\d+)_gi',f).groups()
    d=json.load(open(f)); st=d['steps']; n=0; first=None
    for k,s in enumerate(st):
        a=s.get('action') or {}
        if s['actor']=='A' and a.get('type')=='CAST_SPELL' and a.get('cardName')=='Sterling Grove':
            same=[t for t in st[k+1:k+8] if t['round']==s['round'] and t['phase']==s['phase'] and t['actor']=='A']
            if any((t.get('action') or {}).get('type')=='ABILITY' and (t.get('action') or {}).get('cardName')=='Sterling Grove' for t in same):
                n+=1; first=first or s['round']
    res[(arm,opp,i)]=(n,first,d['result']['winner']=='A')
c=collections.Counter()
for (arm,opp,i),(n,fr,w) in res.items():
    if arm!='draft': continue
    g=res.get(('generic',opp,i))
    if not g: continue
    key=('draft>gen' if n>g[0] else 'draft<gen' if n<g[0] else 'equal')
    c[key,'pairs']+=1; c[key,'dwin']+=w; c[key,'gwin']+=g[2]
    if key!='equal': print(opp,i,'draft',n,fr,w,'generic',g[0],g[1],g[2])
print(dict(c))
