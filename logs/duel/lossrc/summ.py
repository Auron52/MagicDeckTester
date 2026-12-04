import json, sys, glob, os, re, collections
import os
T=os.environ.get('TR','/workspaces/MagicDeckTester/build/scratch/duel/lossrc/trace')
ERR=os.environ.get('ER','/workspaces/MagicDeckTester/build/scratch/duel/lossrc/batch.err')
duel={}; turns=collections.defaultdict(list)
for l in open(ERR):
    if l.startswith('[duel] '):
        d=dict(kv.split('=',1) for kv in l.split()[1:]); duel[d['job']]=d
    elif l.startswith('[duel-turn]') or l.startswith('[duel-msg]') or l.startswith('[duel-block]'):
        m=re.search(r'job=(\S+)',l); turns[m.group(1)].append(l.strip())
SHORT={'Enchanted Evening':'EE','Calming Verse':'Verse','Sterling Grove':'Grove','Utopia Sprawl':'Sprawl','Wild Growth':'WGrowth',
 'Temple Garden':'TGarden','Windswept Heath':'Heath','Wooded Foothills':'Foothills','Enchantress\'s Presence':'Presence',
 'Idyllic Tutor':'Tutor','Opalescence':'Opal','Force of Vigor':'FoV','Parallax Wave':'Wave','Sunpetal Grove':'Sunpetal','Oblivion Ring':'ORing','Exploration':'Explor'}
def sh(n): return SHORT.get(n,n)
def render(job):
    a=json.load(open(glob.glob(f'{T}/{job}_gi*_A.json')[0])); b=json.load(open(glob.glob(f'{T}/{job}_gi*_B.json')[0]))
    def namemap(side):
        names={}
        for att in side.get('mulliganSequence',[]):
            for c in att['hand']: names[c['card']]=c['cardName']
        for t in side['turns']:
            for ac in t['actions']: names.setdefault(ac.get('card'),ac.get('cardName'))
            for p in t['boardAfter']['battlefield']: names.setdefault(p['card'],p['cardName'])
        return names
    d=duel.get(job,{})
    out=[f"=== {job} a_play={d.get('a_play')} winner={d.get('winner')} round={d.get('round')} a_life={d.get('a_life')}"]
    out.append('EE mull: '+' | '.join(f"{'keep' if m['kept'] else 'mull'}:{','.join(sh(c['cardName']) for c in m['hand'])}" for m in a['mulliganSequence']))
    out.append('OP mull: '+' | '.join(f"{'keep' if m['kept'] else 'mull'}:{','.join(c['cardName'] for c in m['hand'])}" for m in b['mulliganSequence']))
    for side,tag in ((a,'EE'),(b,'OP')):
        names=namemap(side)
        byturn=collections.OrderedDict()
        for t in side['turns']: byturn.setdefault(t['turn'],[]).append(t)
        for tn,phs in byturn.items():
            acts=[]
            for ph in phs:
                for ac in ph['actions']:
                    ty=ac['type']; nm=ac.get('cardName','')
                    if ty in ('PLAY_LAND','CAST_SPELL','ACTIVATE','ATTACK','ABILITY','REVEAL','DISCARD'):
                        x=f"{ty[:4]}:{sh(nm)}"
                        if ty=='ATTACK': x='ATK'+(f"[{ac.get('damage','')}]" if 'damage' in ac else '')
                        if ty in('ABILITY',) : x=f"AB:{sh(nm)}:{ac.get('ability','')[:30]}"
                        if ty=='REVEAL': x=f"REV:{sh(nm)}"
                        acts.append(x)
            last=phs[-1]['boardAfter']
            hand=','.join(sh(names.get(c,str(c))) for c in last['hand'])
            bf=','.join(sh(p['cardName'])+('*' if p.get('tapped') else '') for p in last['battlefield'] if not p.get('isLand'))
            nl=sum(1 for p in last['battlefield'] if p.get('isLand'))
            obf=','.join(sh(p['cardName']) for p in last.get('opponentBattlefield',[]) if not p.get('isLand'))
            out.append(f"{tag} T{tn} life {last['playerLife']}/{last['opponentLife']} lands={nl} | {' '.join(acts)} || hand:{hand} || bf:{bf} || opp:{obf}")
    for l in turns.get(job,[]):
        if '[duel-msg]' in l or '[duel-block]' in l: out.append('  '+re.sub(r'job=\S+ gi=\d+ ','',l))
    return '\n'.join(out)
for job in sys.argv[1:]: print(render(job)); print()
