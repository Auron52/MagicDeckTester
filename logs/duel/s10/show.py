import json,sys
d=json.load(open(sys.argv[1]))
for t in d['turns']:
    for a in t.get('actions',[]):
        extra={k:v for k,v in a.items() if k not in ('card','cardName','type')}
        print(t.get('turn',t.get('turnNumber','?')), a.get('type'), a.get('cardName'), json.dumps(extra)[:300])
    ba=t.get('boardAfter')
    if ba and len(sys.argv)>2: print('   board', json.dumps(ba)[:600])
