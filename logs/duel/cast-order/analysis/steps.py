import json,sys,glob
# steps.py <dir> <arm> <opp__NN> <from> <to> [side]: dump steps with A board summary
D,arm,x,a,b=sys.argv[1:6]; a=int(a); b=int(b)
f=json.load(open(glob.glob(f'{D}/out/trace/CO_{arm}__{x}_gi*_duel.json')[0]))
for s in f['steps'][a:b]:
    t=s.get('text','') or json.dumps(s.get('action'))
    print(f"[{s['seq']}] r{s['round']} {s['phase']} {s['actor']} {s['kind']}: {t[:300]}")
    if 'boards' in s and s['kind'] in ('SYNC','END_TURN','BEGIN','TURN') or s['kind']=='END_TURN':
        for side in ('A','B'):
            bd=s['boards'][side]
            bf=[(c['cardName']+('(T)' if c.get('tapped') else '')) for c in bd['battlefield']]
            print(f"      {side} life {bd['life']} bf {bf} hand {[c['cardName'] for c in bd['hand']]} gy {[c['cardName'] for c in bd['graveyard']]}")
