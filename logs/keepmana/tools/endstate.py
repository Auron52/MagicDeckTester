# End-state summary of unwon games in a log dir. Usage: endstate.py LOGDIR
import json,glob,collections,sys
el=('Emrakul, the Aeons Torn','Ulamog, the Ceaseless Hunger','Kozilek, Butcher of Truth')
rows=[]
for f in glob.glob(sys.argv[1]+'/*.json'):
    d=json.load(open(f))
    if d['result']['winner']=='player': continue
    num={n:name for name,ns in d['cardNumbering'].items() for n in ns}
    last=[t for t in d['turns'] if t['turn']<=8][-1]
    b=last['boardAfter']
    bf=collections.Counter(x['cardName'] for x in b['battlefield'])
    hand=collections.Counter(num.get(x if isinstance(x,int) else x.get('card'),'?') for x in b['hand'])
    lands=sum(1 for x in b['battlefield'] if x.get('isLand'))
    rows.append((d['gameNumber'],len(d['openingHand']),lands,dict(bf),dict(hand),b['opponentLife']))
print('unwon',len(rows))
c=collections.Counter()
for r in rows:
    c['kept%d'%r[1]]+=1
    c['lands<=5' if r[2]<=5 else 'lands>=6']+=1
    if any(e in r[4] for e in el): c['eldrazi_in_hand']+=1
    if not any(e in r[4] or e in r[3] for e in el): c['no_eldrazi_seen']+=1
    if any(e in r[3] for e in el): c['eldrazi_on_bf']+=1
    if 'Omnath, Locus of Mana' in r[3]: c['omnath_bf']+=1
    if 'Eye of Ugin' in r[3]: c['eye_bf']+=1
    if r[5]<20: c['opp_damaged']+=1
print(dict(c))
if len(sys.argv)>2:
    for r in sorted(rows)[:int(sys.argv[2])]: print(r)
