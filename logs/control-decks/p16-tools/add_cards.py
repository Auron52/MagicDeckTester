import json, sys
wt = sys.argv[1]
cj = wt + '/src/cards/data/cards.json'
s = open(cj, encoding='utf-8').read()
needle = {
 "name": "Pithing Needle",
 "mana_cost": "{1}",
 "types": ["Artifact"],
 "subtypes": [],
 "keywords": [],
 "oracle_text": "As this artifact enters, choose a card name.\nActivated abilities of sources with the chosen name can't be activated unless they're mana abilities. [P16 MODELLED. NAME (as_enters_choose_card_name): chosen as it enters on every entry route, stored per OBJECT in Permanent::lens_imprinted_land (the shared per-permanent card-name slot; public, on the duel wire, folded into every state key). SEARCHED: one CastFromHand variant per candidate name (Action::tutor_target \"NAME:<name>\", read at the universal enter cascade in both worlds); the menu is NeedleNameMenu -- the INERT class (the empty name: blocks nothing; stands for every name nothing in the game activates AND every name only WE hold, a sound dominance fold: an activated ability is never mandatory, so being unable to activate our own never helps) plus every distinct name with a NON-MANA activated ability (CardDefinition::nonmana_activation) among the opponent's cards in every zone the state holds, plus the duel provider's matchup names (OpponentProfile::decklist); DecisionProvider::NeedleNameCandidates may only order / restrict it, the inert class always stays. Unpinned entries (a put, the playout beyond the horizon) take the menu's front. Human play: the `choose_card_name` list at resolution. STATIC (static_named_activations_blocked): the shared ActivationBlocked predicate -- activated abilities of every source with that name, either player, any zone (cycling from hand, unearth from the graveyard, loyalty abilities -- never mana abilities, CR 605.1a), are refused at every activation site of both worlds and of the duel response menus; mana abilities, triggered and static abilities, casting and special actions (morph face-up, suspend) are untouched. Goldfish: the passive opponent activates nothing worth stopping, so the name is the inert class unless its fetchlands are named (offered, inert for the clock). PARTIAL: a Needle entering as a COPY (Sculpting Steel / Copy Artifact) takes the menu's front (no searched pin on that route yet -- the copy batch's item).]",
 "template": "custom",
 "parameters": {
  "as_enters_choose_card_name": True,
  "static_named_activations_blocked": True
 }
}
karn = {
 "name": "Karn, the Great Creator",
 "mana_cost": "{4}",
 "types": ["Planeswalker"],
 "supertypes": ["Legendary"],
 "subtypes": ["Karn"],
 "keywords": [],
 "oracle_text": "Activated abilities of artifacts your opponents control can't be activated.\n+1: Until your next turn, up to one target noncreature artifact becomes an artifact creature with power and toughness each equal to its mana value.\n\u22122: You may reveal an artifact card you own from outside the game or choose a face-up artifact card you own in exile. Put that card into your hand. [P16 MODELLED. STATIC (static_opp_artifact_abilities_cant_activate): the shared ActivationBlocked predicate -- every activated ability of a permanent an opponent of Karn's controller controls that is an artifact NOW (Mycosynth Lattice / Liquimetal grants count), MANA ABILITIES INCLUDED (Karn ruling: anything with a colon; read by ManaDefOf, the payer's usable() and the rollback / ledger source tests), battlefield only (Karn ruling); goldfish-inert (the passive opponent has no artifacts). +1 (animate_target_noncreature_artifact_mv): 'up to one' target, SEARCHED: one ActivateLoyalty variant per legal target (any noncreature artifact on either side, read at enumeration, Action::enchant_target) PLUS the no-target variant; the P15 hook ApplyMvAnimationUntilNextTurn (layer 4 Creature + 7b base P/T = mana value, prior types kept, CR 205.1b) lasting until Karn's controller's next turn (ExpireMvAnimations at both worlds' turn starts); a 0/0 dies at the SBA checkpoint; an Equipment that becomes a creature falls off (CR 301.5c). Target re-checked at resolution. -2 (wish_artifact_or_own_exile): SEARCHED, one ActivateLoyalty variant per distinct eligible NAME (Action::tutor_target) plus the decline ('you may'): the SIDEBOARD's artifact cards (the wish toolbox, Living Wish precedent; USER Q4 default: reachable in goldfish and duel, each copy consumed, no shuffle) and the face-up artifact cards we own in exile. Human play: the existing loyalty menu (one variant per target / name). Legendary: legend rule with the searched keep. DUEL: the static binds the opponent's own process (Karn projects with its definition, CrossSideCard); the +1 on an OPPOSING permanent crosses only once the walker loyalty-crossing work lands (W3, wip/duel-midburn-integrated) -- until then it is offered on our own artifacts in the duel (DEFERRED: opposing targets in the duel).]",
 "template": "custom",
 "parameters": {
  "loyalty_start": 5,
  "static_opp_artifact_abilities_cant_activate": True,
  "loyalty_abilities": [
   {"delta": 1, "effect": "animate_target_noncreature_artifact_mv"},
   {"delta": -2, "effect": "wish_artifact_or_own_exile", "amount": 1}
  ]
 }
}
def block(c):
    txt = json.dumps(c, indent=1, ensure_ascii=False)
    return '\n'.join('  ' + l for l in txt.split('\n'))
# insert after the Mycosynth Lattice entry
i = s.index('   "name": "Mycosynth Lattice"')
j = s.index('\n  },\n', i) + len('\n  },\n')
ins = block(needle) + ',\n' + block(karn) + ',\n'
s = s[:j] + ins + s[j:]
json.loads(s)
open(cj, 'w', encoding='utf-8').write(s)
# scryfall reference
rf = wt + '/src/cards/data/scryfall_reference.json'
r = open(rf, encoding='utf-8').read()
rows = {
 "Karn, the Great Creator": {"cmc": 4.0, "keywords": [], "mana_cost": "{4}",
   "oracle_text": "Activated abilities of artifacts your opponents control can't be activated.\n+1: Until your next turn, up to one target noncreature artifact becomes an artifact creature with power and toughness each equal to its mana value.\n\u22122: You may reveal an artifact card you own from outside the game or choose a face-up artifact card you own in exile. Put that card into your hand.",
   "power": None, "toughness": None, "type_line": "Legendary Planeswalker \u2014 Karn"},
 "Pithing Needle": {"cmc": 1.0, "keywords": [], "mana_cost": "{1}",
   "oracle_text": "As this artifact enters, choose a card name.\nActivated abilities of sources with the chosen name can't be activated unless they're mana abilities.",
   "power": None, "toughness": None, "type_line": "Artifact"},
}
rd = json.loads(r)
for k, v in rows.items():
    assert k not in rd
# insert keeping sorted order: find the first key greater than ours
for k, v in rows.items():
    keys = list(json.loads(r).keys())
    nxt = next(x for x in keys if x > k)
    pos = r.index('\n  ' + json.dumps(nxt, ensure_ascii=False) + ': {')
    txt = json.dumps({k: v}, indent=2, ensure_ascii=False)
    body = '\n'.join(txt.split('\n')[1:-1])
    r = r[:pos] + '\n' + body + ',' + r[pos:]
json.loads(r)
open(rf, 'w', encoding='utf-8').write(r)
print("ok")
