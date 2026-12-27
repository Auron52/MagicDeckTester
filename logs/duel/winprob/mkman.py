#!/usr/bin/env python3
"""Win-probability A/B manifest: every ordered pairing of the small set x N deals x arms.
Seeds: the set6/census convention (A seed 95100xx-style) + 500000, gi + 5000 (disjoint from the census).
Arms (treatment on side A only, so each ordered pairing measures the treated deck against an untreated opponent;
both seat orders of every pair are covered): BASE, WP (MTG_DUEL_WINPROB), optionally WPF (WP + a_develop_turns = A's depth).
usage: mkman.py out.json N arm[,arm...]"""
import json, sys
DECKS = {'EE': 'Enchanted Evening', 'Stompy': 'Stompy Surprise', 'Merfolk': 'Merfolk', 'Cyclone': 'Unpredictable Cyclone',
         'MBurn': 'Midrange Burn'}
DEPTH = {'EE': 5, 'Merfolk': 5, 'MBurn': 5, 'Stompy': 6, 'Cyclone': 6}
ORDER = ['EE', 'Stompy', 'Merfolk', 'Cyclone', 'MBurn']
out, N, arms = sys.argv[1], int(sys.argv[2]), sys.argv[3].split(',')
jobs = []
pi = 0
for a in ORDER:
    for b in ORDER:
        if a == b: continue
        # one deal block per UNORDERED pair, shared by both seat orders (seat swap uses the same two seeds)
        key = tuple(sorted((ORDER.index(a), ORDER.index(b))))
        pair_ix = [(i, j) for i in range(5) for j in range(i + 1, 5)].index(key)
        for d in range(N):
            base = 10000001 + pair_ix * 100 + d
            sa, sb = (base + 10000, base) if ORDER.index(a) < ORDER.index(b) else (base, base + 10000)
            gi = 12000 + pair_ix * 100 + d
            for arm in arms:
                dj = {"deck": f"decks/{DECKS[b]}/{DECKS[b]}.cod", "profile": f"decks/{DECKS[b]}/{DECKS[b]}.profile.json",
                      "seed": sb, "game_index": gi, "race": "on", "respond": "on", "develop": "on", "develop_alt": "on",
                      "a_turn_budget_ms": 100, "b_turn_budget_ms": 100, "log": True, "nc": "on", "nc_known": "on",
                      "a_nc_k": 8, "b_nc_k": 8, "budget_ms": 20}
                j = {"deck": f"decks/{DECKS[a]}/{DECKS[a]}.cod", "profile": f"decks/{DECKS[a]}/{DECKS[a]}.profile.json",
                     "games": 1, "max_turns": 15, "weight": 40000, "same_seed_inflight": 0,
                     "name": f"WPAB__{a}__{b}__{d:02d}__{arm}", "seed": sa, "game_index": gi, "duel": dj, "budget_ms": 20}
                if arm in ('WP', 'WPF'):
                    j["flags"] = {"MTG_DUEL_WINPROB": True}
                if arm == 'WPF':
                    dj["a_develop_turns"] = DEPTH[a]
                jobs.append(j)
json.dump({"jobs": jobs}, open(out, 'w'), indent=0)
print(len(jobs), 'jobs')
