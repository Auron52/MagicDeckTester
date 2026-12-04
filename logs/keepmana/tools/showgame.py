import json,glob,sys
f=glob.glob(sys.argv[1]+'/*_game_%s.json'%sys.argv[2])[0]; d=json.load(open(f))
num={n:name for name,ns in d['cardNumbering'].items() for n in ns}
print('result',d['result'],'kept',[c['cardName'] for c in d['openingHand']])
for t in d['turns']:
    acts=[(a.get('type'),a.get('cardName'),a.get('manaPaid','')) for a in t['actions'] if a.get('type')!='ATTACK' or True]
    extra=''
    if t['phase'] in ('MAIN_2','END','CLEANUP') or t is d['turns'][-1]:
        b=t['boardAfter']; extra=' | hand=%s opp=%s'%([num.get(x if isinstance(x,int) else x.get('card')) for x in b['hand']], b['opponentLife'])
    if acts or extra: print(t['turn'],t['phase'],acts,extra)
