#!/usr/bin/env python3
"""Side-by-side CPU manifest: per chunk, per deck, the three arms (off / on uncached / memo / memo + realised-pain trigger) on identical games,
interleaved so every arm runs at the same time under the same contention. Usage: make_sbs_manifest.py OUT.json"""
import json, sys
DECKS = [('selesnya_lifegain', 'Selesnya Lifegain', 300), ('cmc_burn', 'CMC Burn', 300), ('fungus', 'Fungus', 300),
         ('melira_pod', 'Melira Pod', 150), ('eldrazi_displacer_flicker', 'Eldrazi Displacer Flicker', 150)]
ARMS = [('off', {'MTG_LINE_PAYER_LIFE': False}),
        ('nomemo', {'MTG_LINE_PAYER_LIFE_MEMO': False, 'MTG_LINE_PAYER_LIFE_PAINX': False,
                    'MTG_LINE_PAYER_LIFE_PASS2': False}),                       # the lever as committed
        ('memo', {'MTG_LINE_PAYER_LIFE_PAINX': False, 'MTG_LINE_PAYER_LIFE_PASS2': False}),
        ('both', {'MTG_LINE_PAYER_LIFE_PASS2': False}),                         # memo + realised-pain trigger
        ('final', {})]                                                          # + the third held pass (play change)
CHUNK = 10
SEED = 9740001
jobs = []
for c in range(0, 300, CHUNK):
    for key, name, n in DECKS:
        if c >= n:
            continue
        for arm, flags in ARMS:
            j = {'name': f'{key}__{arm}__c{c:03d}', 'deck': f'decks/{name}/{name}.cod', 'games': CHUNK, 'seed': SEED + c,
                 'game_index': c, 'profile': f'decks/{name}/{name}.profile.json'}
            if flags:
                j['flags'] = flags
            jobs.append(j)
json.dump({'jobs': jobs}, open(sys.argv[1], 'w'), indent=1)
print(len(jobs), 'jobs')
