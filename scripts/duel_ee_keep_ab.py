#!/usr/bin/env python3
"""Paired DISAGREEMENT A/B for Enchanted Evening's duel hand evaluator (MTG_DUEL_EE_HANDEVAL, ai/duel/EeHandEval.h).

docs/design/duel-keep-policy-proposal.md section "Validation". Two arms that differ ONLY in EE's lever:
  NEW = MTG_DUEL_EE_HANDEVAL on (the default), OLD = off (profile keep + clairvoyant bottom + generic discard).
Only seeds whose EE opening differs between the arms are worth full games (an identical opening plays an identical game
until the first cleanup discard, which is rare in EE's first turns), so the run has two stages with a real data
dependency between them:
  screen   both arms, every seed, max_turns 1: the mulligan is all that is played. NEW's keep and bottom do not depend on
           max_turns; OLD's keep does not either, but its CLAIRVOYANT BOTTOM plays goldfish rollouts to max_turns, so
           an OLD bottom in the screen is not the real one: a seed where OLD mulligans is always selected.
  select   reads both screens' [duel-cost] lines (EE side's kept hand + mulligan count) and writes the full A/B manifest
           with the selected seeds, both arms, full max_turns.
  report   paired win% of EE (NEW minus OLD) per opponent and seat, with the paired standard error, plus the opening
           of every selected pair (for reading the changed decisions).
Usage:
  scripts/duel_ee_keep_ab.py screen  --out DIR [--seeds 60]
  scripts/duel_ee_keep_ab.py select  --out DIR
  scripts/duel_ee_keep_ab.py report  --out DIR
"""
import argparse, json, math, os, re, sys
from collections import defaultdict

OPPS = {
    'Stompy': 'decks/Stompy Surprise/Stompy Surprise',
    'Merfolk': 'decks/Merfolk/Merfolk',
    'Cyclone': 'decks/Unpredictable Cyclone/Unpredictable Cyclone',
    'MBurn': 'decks/Midrange Burn/Midrange Burn',
}
EE = 'decks/Enchanted Evening/Enchanted Evening'
EE_SEED, OPP_SEED, GI = 9600000, 9610000, 8000
# The probe settings of the set6 review (build/scratch/ctl-integrated/probe_ctlint5/manifest.json).
DUEL_COMMON = {"race": "on", "respond": "on", "develop": "on", "develop_alt": "on", "a_turn_budget_ms": 100,
               "b_turn_budget_ms": 100, "log": True, "nc": "on", "nc_known": "on", "a_nc_k": 8, "b_nc_k": 8,
               "budget_ms": 20}
ARMS = {'NEW': True, 'OLD': False}

def job(opp, seat, i, arm, max_turns):
    ee_a = seat == 'EEA'
    a_deck, b_deck = (EE, OPPS[opp]) if ee_a else (OPPS[opp], EE)
    a_seed, b_seed = (EE_SEED + i, OPP_SEED + i) if ee_a else (OPP_SEED + i, EE_SEED + i)
    flag = {"MTG_DUEL_EE_HANDEVAL": ARMS[arm]}
    name = f'EEK_{arm}__{"EE__" + opp if ee_a else opp + "__EE"}__{i:03d}'
    d = dict(DUEL_COMMON, deck=b_deck + '.cod', profile=b_deck + '.profile.json', seed=b_seed, game_index=GI + i)
    j = {"deck": a_deck + '.cod', "profile": a_deck + '.profile.json', "games": 1, "max_turns": max_turns,
         "weight": 40000, "same_seed_inflight": 0, "name": name, "seed": a_seed, "game_index": GI + i, "duel": d,
         "budget_ms": 20}
    if ee_a: j["flags"] = flag
    else: d["b_flags"] = flag
    return j

def parse_cost(path):
    """{job name: {side: (hand, mull)}} from [duel-cost] lines; the LAST attempt segment wins."""
    out = {}
    if not os.path.exists(path): return out
    for line in open(path, errors='replace'):
        m = re.match(r'\[duel-cost\] job=(\S+) gi=\d+ side=([AB]) .*?hand=(\S+) mull=(\S+)', line)
        if m: out.setdefault(m.group(1), {})[m.group(2)] = (m.group(3), m.group(4))
    return out

def parse_results(path):
    out = {}
    if not os.path.exists(path): return out
    for line in open(path, errors='replace'):
        m = re.match(r'\[duel\] job=(\S+) .*?winner=(\S+)', line)
        if m: out[m.group(1)] = m.group(2)
    return out

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('stage', choices=['screen', 'select', 'report'])
    ap.add_argument('--out', required=True)
    ap.add_argument('--seeds', type=int, default=60)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    if a.stage == 'screen':
        jobs = [job(o, s, i, arm, 1) for arm in ARMS for o in OPPS for s in ('EEA', 'EEB') for i in range(a.seeds)]
        json.dump({"jobs": jobs}, open(f'{a.out}/manifest_screen.json', 'w'), indent=1)
        json.dump({"seeds": a.seeds}, open(f'{a.out}/screen.meta.json', 'w'))
        print(f'{len(jobs)} screen jobs -> {a.out}/manifest_screen.json')
        return
    seeds = json.load(open(f'{a.out}/screen.meta.json'))['seeds']
    if a.stage == 'select':
        cost = parse_cost(f'{a.out}/screen/batch.err')
        sel, why = [], defaultdict(int)
        for o in OPPS:
            for s in ('EEA', 'EEB'):
                side = 'A' if s == 'EEA' else 'B'
                for i in range(seeds):
                    n_new = job(o, s, i, 'NEW', 1)['name']; n_old = job(o, s, i, 'OLD', 1)['name']
                    hn = cost.get(n_new, {}).get(side); ho = cost.get(n_old, {}).get(side)
                    if hn is None or ho is None: why['missing'] += 1; continue
                    old_mulled = len(ho[0].split(',')) < 7
                    if hn[0] != ho[0]: why['hand differs'] += 1
                    elif old_mulled: why['old mulligan (bottom unscreened)'] += 1
                    else: why['same'] += 1; continue
                    sel.append((o, s, i))
        jobs = [job(o, s, i, arm, 15) for (o, s, i) in sel for arm in ARMS]
        json.dump({"jobs": jobs}, open(f'{a.out}/manifest_ab.json', 'w'), indent=1)
        json.dump([list(x) for x in sel], open(f'{a.out}/selected.json', 'w'))
        print(dict(why), f'-> {len(sel)} pairs, {len(jobs)} games -> {a.out}/manifest_ab.json')
        return
    # report
    sel = [tuple(x) for x in json.load(open(f'{a.out}/selected.json'))]
    res = parse_results(f'{a.out}/ab/batch.err')
    cost = parse_cost(f'{a.out}/ab/batch.err')
    cells = defaultdict(list)
    for (o, s, i) in sel:
        side = 'A' if s == 'EEA' else 'B'
        rn = res.get(job(o, s, i, 'NEW', 15)['name']); ro = res.get(job(o, s, i, 'OLD', 15)['name'])
        if rn is None or ro is None: continue
        cells[(o, s)].append((int(rn == side), int(ro == side)))
        hn = cost.get(job(o, s, i, 'NEW', 15)['name'], {}).get(side); ho = cost.get(job(o, s, i, 'OLD', 15)['name'], {}).get(side)
        print(f'{o:8s} {s} {i:03d}  NEW {"W" if rn == side else "L"} hand={hn}  OLD {"W" if ro == side else "L"} hand={ho}')
    allp = []
    print('\ncell            pairs  NEW%   OLD%   diff   se')
    for k in sorted(cells):
        v = cells[k]; allp += v
        d = [x - y for x, y in v]; n = len(d); m = sum(d) / n
        se = math.sqrt(sum((x - m) ** 2 for x in d) / max(1, n - 1) / n)
        print(f'{k[0]:8s} {k[1]}  {n:5d}  {100*sum(x for x,_ in v)/n:5.1f}  {100*sum(y for _,y in v)/n:5.1f}  {100*m:+5.1f}  {100*se:4.1f}')
    if allp:
        d = [x - y for x, y in allp]; n = len(d); m = sum(d) / n
        se = math.sqrt(sum((x - m) ** 2 for x in d) / max(1, n - 1) / n)
        print(f'ALL             {n:5d}  diff {100*m:+.1f}pp  se {100*se:.1f}pp')

if __name__ == '__main__':
    main()
