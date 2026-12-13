#!/usr/bin/env python3
"""upkeep_facts.py <trace.json> : for the winning turn W, facts about the upkeep before W's draw:
doth_resolved (a DotH left our battlefield between prev turn end and W's first record), opp creatures at
prev turn end, spawns arriving before W, survivors (Varchild gifts) arriving, spirits arriving."""
import json,sys
def facts(p):
    d=json.load(open(p)); W=d['result'].get('turn'); T=d['turns']
    out={'win':W}
    if not W or W<=0: return out
    prev=[t for t in T if t['turn']==W-1]; cur=[t for t in T if t['turn']==W]
    if not prev or not cur: return out
    pb=prev[-1]['boardAfter']; cb=cur[0]['boardAfter']
    mine=lambda b:[x for x in b.get('battlefield',[])]
    pd={x['card'] for x in mine(pb) if x['cardName']=='Defense of the Heart'}
    cd={x['card'] for x in mine(cb) if x['cardName']=='Defense of the Heart'}
    out['doth_resolved']=len(pd-cd)
    oc=lambda b:[x for x in b.get('opponentBattlefield',[]) if not x.get('isLand')]
    po=oc(pb); out['opp_prev_end']=len(po)
    pn={x['card'] for x in po}
    # creatures in W's first record that were not there at prev end (survivors of the sweep only) -- the sweep
    # hides most; so also report what the draw record's actions/notes say
    new=[x['cardName'] for x in oc(cb) if x['card'] not in pn]
    out['new_visible']=new
    out['opp_life_prev']=pb.get('opponentLife'); out['opp_life_draw']=cb.get('opponentLife')
    out['wurms_in']=len([x for x in mine(cb) if x['cardName']=='Massacre Wurm'])-len([x for x in mine(pb) if x['cardName']=='Massacre Wurm'])
    out['orchards']=len([x for x in mine(pb) if x['cardName']=='Forbidden Orchard'])
    out['varchild']=len([x for x in mine(pb) if x['cardName']=="Varchild's War-Riders"])
    return out
for p in sys.argv[1:]: print(p.split('/')[-1], facts(p))
