#!/usr/bin/env python3
"""Tabulate the duel prune census (spd-prunefw; docs/design/duel-spd-prunefw.md section 6).

A run with MTG_DUEL_PRUNE_CENSUS=1 prints, at the end of each side's half-turn, one line per would-be prune recorded at a
root-equivalent decision:
  [prune-census] job= gi= round= side= cat= n= narrowed=0|1 reopen=<reasons|-> keep=<a|b> all=<a|b|c>
                 left_hand=<our cards that left the hand this half-turn> lands_in=<our lands that entered>
Every value is one token: spaces in card/deck names are printed as '_' (both keep/all and left_hand/lands_in use the
same spelling, so matching is exact). Reopen reasons are comma-separated. Plus per-category node counters ([prune-census-sum] evals= would_narrow= reopened=).
int13k-g: the deck prunes that do not go through the gate (SpdPrunes.h: cyc_self_remand, cyc_ulamog_opp, cyc_take_free,
ee_fcast_wave_windows; AggroPrunes.h: the UPPER_CASE lever names) feed the same counters, and every process prints one
[prune-census-total] cat= evals= would_narrow= reopened= line per category at exit (all threads, every route): the
"-- totals" block below. AggroPrunes' per-call detail lines are tagged [prune-census-site] (not parsed here).

For each category this prints: records, how often the prune would have applied (narrowed and not reopened), the reopen
reasons, and the SAFETY number: of the applied records, how many times the option the full search actually played was one
the prune would have CUT (a "cut-chosen" record). Those records are the repro list for the USER's prune-by-prune review.

Matching rules per category:
  land_canon   the played land (lands_in) must be in keep;
  early_land   keep = land only: a half-turn with no land entering (lands_in = -) while a land was in hand is cut-chosen;
  other        any card named in left_hand that is in all but not in keep is cut-chosen (deck agents: use card names as
               labels so this works).
Usage: duel_prune_census.py <batch.err> [--cat NAME] [--show N]
"""
import argparse
import collections
import re
import sys

LINE = re.compile(r'\[prune-census\] (.*)$')
SUM = re.compile(r'\[prune-census-sum\] (.*)$')
TOTAL = re.compile(r'\[prune-census-total\] (.*)$')
KV = re.compile(r'(\w+)=(\S*)')


def parse(path):
    recs, sums, totals = [], [], []
    with open(path, errors='replace') as fh:
        for ln in fh:
            m = LINE.search(ln)
            if m:
                recs.append(dict(KV.findall(m.group(1))))
                continue
            m = SUM.search(ln)
            if m:
                sums.append(dict(KV.findall(m.group(1))))
                continue
            m = TOTAL.search(ln)
            if m:
                totals.append(dict(KV.findall(m.group(1))))
    return recs, sums, totals


def split(v):
    return [] if v in ('', '-') else v.split('|')


def cut_chosen(r):
    cat = r.get('cat')
    keep, allo = set(split(r.get('keep', ''))), set(split(r.get('all', '')))
    lands, left = split(r.get('lands_in', '')), split(r.get('left_hand', ''))
    if cat == 'land_canon':
        played = [x for x in lands if x in allo]
        return bool(played) and not any(x in keep for x in played)
    if cat == 'early_land':
        return keep == {'land'} and not lands
    return any(x in allo and x not in keep for x in left)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('err')
    ap.add_argument('--cat')
    ap.add_argument('--show', type=int, default=10)
    a = ap.parse_args()
    recs, sums, totals = parse(a.err)
    by = collections.defaultdict(list)
    for r in recs:
        if a.cat and r.get('cat') != a.cat:
            continue
        by[r.get('cat', '?')].append(r)
    if not by and not totals:
        print('no [prune-census] lines (was MTG_DUEL_PRUNE_CENSUS=1 set, and did a deck opt in?)')
        return 1
    for cat, rs in sorted(by.items()):
        # opp_promote / opp_demote are informational (they shape the keep set, they do not reopen it).
        applied = [r for r in rs if r.get('narrowed') == '1' and all(
            x in ('opp_promote', 'opp_demote') for x in split(r.get('reopen', '-').replace(',', '|')))]
        reasons = collections.Counter()
        for r in rs:
            for x in split(r.get('reopen', '-').replace(',', '|')):
                reasons[x] += 1
        cuts = [r for r in applied if cut_chosen(r)]
        print(f'== {cat}: records={len(rs)} applied={len(applied)} cut_chosen={len(cuts)}'
              f' ({100.0 * len(cuts) / max(1, len(applied)):.1f}% of applied)')
        print('   reopen reasons: ' + (', '.join(f'{k}={v}' for k, v in reasons.most_common()) or '-'))
        by_side = collections.Counter(r.get('side', '?') for r in applied)
        print('   applied by side: ' + (', '.join(f'{k}={v}' for k, v in by_side.most_common()) or '-'))
        for r in cuts[:a.show]:
            print(f"   CUT job={r.get('job')} gi={r.get('gi')} round={r.get('round')} side={r.get('side')} "
                  f"keep={r.get('keep')} all={r.get('all')} played_lands={r.get('lands_in')} left={r.get('left_hand')}")
    tot = collections.defaultdict(lambda: [0, 0, 0])
    for s in sums:
        t = tot[s.get('cat', '?')]
        for i, k in enumerate(('evals', 'would_narrow', 'reopened')):
            t[i] += int(s.get(k, 0) or 0)
    for cat, (e, w, ro) in sorted(tot.items()):
        print(f'-- {cat} nodes (deciding thread only): evals={e} would_narrow={w} ({100.0 * w / max(1, e):.1f}%) '
              f'reopened={ro} ({100.0 * ro / max(1, e):.1f}%)')
    gt = collections.defaultdict(lambda: [0, 0, 0])
    for s in totals:
        if a.cat and s.get('cat') != a.cat:
            continue
        t = gt[s.get('cat', '?')]
        for i, k in enumerate(('evals', 'would_narrow', 'reopened')):
            t[i] += int(s.get(k, 0) or 0)
    for cat, (e, w, ro) in sorted(gt.items()):
        print(f'-- totals {cat} (all threads, every route): evals={e} would_narrow={w} ({100.0 * w / max(1, e):.1f}%) '
              f'reopened={ro} ({100.0 * ro / max(1, e):.1f}%)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
