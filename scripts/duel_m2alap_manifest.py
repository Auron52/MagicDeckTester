#!/usr/bin/env python3
"""Paired duel A/B manifest for the searched duel main 2 and the ALAP main-1 prune (docs/design/duel-main2-alap.md).

Every deal is played once per arm with identical seeds, so arms pair per game. The small set (USER 2026-12-22):
EE / Stompy / Merfolk / Cyclone / MBurn, every ordered pair (so each deck plays both seats against each opponent).

Arms (job name prefix):
  BASE   both sides MTG_DUEL_SECOND_MAIN=0       the pre-change duel (main 2 only for a deck whose goldfish play uses it)
  M2     both sides default                      the searched duel main 2 (default ON)
  ALAP   both sides MTG_DUEL_ALAP_M1=1           M2 plus the ALAP main-1 prune on both sides
  ALAPA  side A only MTG_DUEL_ALAP_M1=1          M2 plus the prune on the deck in seat A only: the clean per-deck
                                                 measurement (the opponent is the M2 control) and the DPE arm,
                                                 since only one side's levers differ (duel_dpe.py's decider = a)

Side A's levers are the job's "flags"; side B's are "duel": {"b_flags": ...}. A top-level "b_flags" was silently ignored
before 2026-12-26 and is now refused by BatchRunner.

usage: duel_m2alap_manifest.py <out.json> [--deals N] [--set 1|2] [--arms BASE,M2,ALAP,ALAPA] [--census]
  --set 1 = seeds 9301001.. (the A/B), --set 2 = seeds 9401001.. (the confirmation set, USER 2026-12-22: confirm a loss
  on a second seed set before calling it real).
"""
import argparse, json

DECKS = {
    'EE': 'decks/Enchanted Evening/Enchanted Evening',
    'Stompy': 'decks/Stompy Surprise/Stompy Surprise',
    'Merfolk': 'decks/Merfolk/Merfolk',
    'Cyclone': 'decks/Unpredictable Cyclone/Unpredictable Cyclone',
    'MBurn': 'decks/Midrange Burn/Midrange Burn',
}
# The duel settings of the stage-3 small-set runs (build/scratch/duel/stage3_stack/manifest.json).
DUEL = {'race': 'on', 'respond': 'on', 'develop': 'on', 'develop_alt': 'on', 'a_turn_budget_ms': 100,
        'b_turn_budget_ms': 100, 'log': True, 'nc': 'on', 'nc_known': 'on', 'a_nc_k': 8, 'b_nc_k': 8, 'budget_ms': 20}
ARMS = {
    'BASE': ({'MTG_DUEL_SECOND_MAIN': False}, {'MTG_DUEL_SECOND_MAIN': False}),
    'M2': (None, None),
    'ALAP': ({'MTG_DUEL_ALAP_M1': True}, {'MTG_DUEL_ALAP_M1': True}),
    'ALAPA': ({'MTG_DUEL_ALAP_M1': True}, None),
}
SEEDS = {1: (9301001, 9311001, 9300), 2: (9401001, 9411001, 9400)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--deals', type=int, default=10, help='deals per ordered deck pair (default 10)')
    ap.add_argument('--set', type=int, default=1, choices=(1, 2))
    ap.add_argument('--arms', default='BASE,M2,ALAP,ALAPA')
    ap.add_argument('--max-turns', type=int, default=15)
    a = ap.parse_args()
    sa, sb, gi0 = SEEDS[a.set]
    arms = a.arms.split(',')
    for x in arms:
        if x not in ARMS:
            raise SystemExit(f'unknown arm {x}')
    jobs, k = [], 0
    names = list(DECKS)
    for da in names:
        for db in names:
            if da == db:
                continue
            for d in range(a.deals):
                for arm in arms:
                    fa, fb = ARMS[arm]
                    duel = dict(DUEL, deck=DECKS[db] + '.cod', profile=DECKS[db] + '.profile.json', seed=sb + k,
                                game_index=gi0 * 10 + k)
                    if fb:
                        duel['b_flags'] = dict(fb)
                    j = {'deck': DECKS[da] + '.cod', 'profile': DECKS[da] + '.profile.json', 'games': 1,
                         'max_turns': a.max_turns, 'weight': 40000, 'same_seed_inflight': 0,
                         'name': f'{arm}__{da}__{db}__{d:02d}', 'seed': sa + k, 'game_index': gi0 * 10 + k,
                         'duel': duel, 'budget_ms': 20}
                    if fa:
                        j['flags'] = dict(fa)
                    jobs.append(j)
                k += 1
    with open(a.out, 'w') as f:
        json.dump({'jobs': jobs}, f, indent=1)
    print(f'{a.out}: {len(jobs)} jobs ({k} deals x {len(arms)} arms: {",".join(arms)}), seed set {a.set}')


if __name__ == '__main__':
    main()
