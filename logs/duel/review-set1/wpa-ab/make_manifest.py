#!/usr/bin/env python3
"""WP-A paired A/B manifest (wp-a-findings.md section 6). ONE pooled batch; binary = mtg.wpa2 (ac2f001ea), whose side-B
lever key is "duel": {"flags": ...} (other branches call it "b_flags"; unify at landing).
Arms (levers set on BOTH sides: job "flags" = side A/EE, duel "flags" = side B):
  DEF  default (model ON, both levers OFF)
  M0   MTG_DUEL_WAVE_MODEL=false
  LH   MTG_DUEL_WAVE_LOOP_HOLD=true
  HX   MTG_DUEL_HEX_TAX_ORDER=true  (Merfolk 40 deals; 5 deals of each other matchup = byte-identity gate check)
Held-out deals: A seed 14400001+1000*m+i, B seed 14500001+1000*m+i, game_index 4400+100*m+i (no manifest under
build/scratch uses 14.4M-14.6M). Set4 job shapes copied from wpc1/ab3 (K8 both sides, NC on, 100 ms turn budgets,
race/respond/develop/develop_alt on; budget_ms 20, Burn 30; max_turns 15).
usage: make_manifest.py <out.json> [--control]   (--control: burn e029 DEF+M0, the side-B arming check; --mburn1: one Midrange Burn deal)"""
import json, sys
EE = ('decks/Enchanted Evening/Enchanted Evening.cod', 'decks/Enchanted Evening/Enchanted Evening.profile.json')
OPP = [  # (tag, deck, profile, budget_ms, weight) -- weight = LPT priority, expensive cells first (section 7)
    ('merfolk', 'decks/Merfolk/Merfolk.cod', 'decks/Merfolk/Merfolk.profile.json', 20, 90000),
    ('stompy', 'decks/Stompy Surprise/Stompy Surprise.cod', 'decks/Stompy Surprise/Stompy Surprise.profile.json', 20, 70000),
    ('cyclone', 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod',
     'decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json', 20, 50000),
    ('mburn', 'decks/Midrange Burn/Midrange Burn.cod', 'decks/Midrange Burn/Midrange Burn.profile.json', None, 40000),
]
# USER 2026-12-22: Midrange Burn replaces Burn in the small set (Burn was agent-built). budget_ms None = omitted (the deck's
# own default), as the small-set census does. The burn e029 control (--control) keeps the old Burn deck: it proved the plumbing.
BURN = ('burn', 'decks/Burn/Burn.txt', 'decks/Burn/Burn.profile.json', 30, 40000)
ARMS = {'DEF': {}, 'M0': {'MTG_DUEL_WAVE_MODEL': False}, 'LH': {'MTG_DUEL_WAVE_LOOP_HOLD': True},
        'HX': {'MTG_DUEL_HEX_TAX_ORDER': True}}
ARM_W = {'DEF': 3, 'LH': 2, 'HX': 1, 'M0': 0}   # M0 = the old (cheaper) search; tie-break the others first

def job(arm, tag, deck, prof, bms, w, a_seed, a_gi, b_seed, b_gi, name):
    d = {'deck': deck, 'profile': prof, 'seed': b_seed, 'game_index': b_gi, 'budget_ms': bms,
         'race': 'on', 'respond': 'on', 'develop': 'on', 'develop_alt': 'on',
         'a_turn_budget_ms': 100, 'b_turn_budget_ms': 100, 'log': True, 'nc': 'on', 'nc_known': 'on',
         'a_nc_k': 8, 'b_nc_k': 8}
    if bms is None: del d['budget_ms']
    j = {'deck': EE[0], 'profile': EE[1], 'games': 1, 'max_turns': 15, 'weight': w + ARM_W[arm],
         'same_seed_inflight': 0, 'name': name, 'seed': a_seed, 'game_index': a_gi}
    if ARMS[arm]:
        j['flags'] = dict(ARMS[arm]); d['flags'] = dict(ARMS[arm])
    j['duel'] = d
    return j

def main():
    out = sys.argv[1]
    jobs = []
    if '--control' in sys.argv:   # burn e029 (wpa repro deal): DEF must be b9013f1733edd3af, M0 d8e9bbe28aba9792
        _, deck, prof, bms, w = BURN
        for arm in ('DEF', 'M0'):
            jobs.append(job(arm, 'burn', deck, prof, bms, w, 8200030, 29, 8100001, 0, f'CTL{arm}__burn__e029'))
    elif '--mburn1' in sys.argv:   # one Midrange Burn deal (first duel ever for the deck): must not abort the batch
        tag, deck, prof, bms, w = OPP[3]
        jobs.append(job('DEF', tag, deck, prof, bms, w, 14403001, 4700, 14503001, 4700, 'CHKDEF__mburn__00'))
    else:
        for m, (tag, deck, prof, bms, w) in enumerate(OPP):
            for i in range(40):
                a_seed, b_seed, gi = 14400001 + 1000 * m + i, 14500001 + 1000 * m + i, 4400 + 100 * m + i
                for arm in ('DEF', 'M0', 'LH', 'HX'):
                    if arm == 'HX' and tag != 'merfolk' and i >= 5: continue
                    jobs.append(job(arm, tag, deck, prof, bms, w, a_seed, gi, b_seed, gi, f'{arm}__{tag}__{i:02d}'))
    if '--parse-only' in sys.argv:   # every game skipped: the batch parses every job and plays nothing
        for j in jobs: j['skip_games'] = [j['game_index']]
    json.dump({'jobs': jobs}, open(out, 'w'), indent=1)
    print(out, len(jobs), 'jobs')

main()
