#!/usr/bin/env python3
"""Classify MTG_ONE_APPLY_CENSUS records (one JSON line per real main phase) into difference classes.

usage: census_classify.py <census.jsonl> [--examples N]

A record is EQUAL when its fingerprint matches (or both sides have won). Every other record gets ONE class, first
match wins, structural classes (the executor did something the census apply structurally cannot mirror) before
mechanism classes. Each class carries its kind:
  1 = executor sequencing / continuation drift (the two appliers follow different policies; neither breaks a rule)
  2 = apply_one wrong on the rules vs the executor's stack / EffectHandler route
  3 = executor wrong (a planned, payable action dropped, or a rule the executor skips)
  4 = census artifact (the bare ApplyPlan outside its solve context cannot reproduce what the executor replays)
  ? = unresolved (needs a per-action trace)
"""
import json, re, sys, collections

def deck_of(job):
    return job.rsplit('_smoke', 1)[0] if job != '-' else 'scenarios'

LISTF = ('hand', 'battlefield', 'graveyard', 'exile', 'tapped', 'counters')

def strip_nums(x):
    return '|'.join(sorted(re.sub(r'^(p\d+:|c\d+:)?(\d+|T):', lambda m: (m.group(1) or '') + '#:', i)
                           for i in x.split('|') if i))

def field(r, f):
    for d in r['diffs']:
        if d['f'] == f:
            return d
    return None

def cast_count(r, side):
    d = field(r, 'spells_cast')
    return int(d[side]) if d else None

DEPLETION = ('Gemstone Mine', 'Remote Farm', 'Sandstone Needle', 'Hickory Woodlot', 'Peat Bog', 'Saprazzan Skerry',
             'Land Cap', 'Lava Tubes', 'River Delta', 'Timberline Ridge', 'Hollow Trees', 'Bottomless Vault',
             'Dwarven Hold', 'Icatian Store', 'Sand Silos', 'Svyelunite Temple', 'Dwarven Ruins')

def classify(r):
    """(class name, kind)"""
    fs = [d for d in r['diffs'] if d['f'] != 'attach']
    if not fs:
        return ('equipment/aura on a different host (or attached on one side only)', '1')
    if r['entries'] > 1:
        return ('executor re-entered the phase (2nd TakeTurn pass)', '1')
    if r['exec_solves'] > 0 or r['exec_bp_resolves'] > 0:
        return ('executor re-solved at a breakpoint', '1')
    if r.get('rec', 0) > 0:
        return ('recorded continuation replayed by executor, re-derived by bare ApplyPlan', '4')
    if r.get('bpch', -1) >= 0:
        return ('searched bp_choice re-derived outside the solve context', '4')
    # copy identity: every list field equal once card numbers are dropped, nothing else differs
    namediff = [d for d in fs if d['f'] in LISTF and strip_nums(d['exec']) != strip_nums(d['apply'])]
    other = [d for d in fs if d['f'] not in LISTF + ('library',)]
    lib = field(r, 'library')
    lib_n_differs = lib is not None and lib['exec'].split(' ')[0] != lib['apply'].split(' ')[0]
    if not namediff and not other and not lib_n_differs:
        return ('which identical copy (card number only)', '1')
    bf, gy = field(r, 'battlefield'), field(r, 'graveyard')
    if bf and gy:
        for name in DEPLETION:
            if (':' + name) in bf['exec_only'] and (':' + name) in gy['apply_only'] and not bf['apply_only']:
                return ('depletion land at 0 counters: applier sacrificed, executor kept', '3')
    if [d['f'] for d in fs] == ['counters'] and 'dmg=' in (fs[0]['exec_only'] + fs[0]['apply_only']):
        return ('damage assigned to a different creature', '1')
    plan = r.get('plan', '')
    names = [x.split('(x')[0].strip() for x in plan.split(' | ')[0].split(' + ')[1:]]
    hx = field(r, 'hand')
    if hx and any((':' + n) in hx['exec_only'] and (':' + n) not in hx['apply_only'] for n in set(names)):
        return ('executor left a planned cast in hand (applier cast it)', '3')
    e, a = cast_count(r, 'exec'), cast_count(r, 'apply')
    bp = 'bp' if r['bp_mask'] else 'nobp'
    if e is not None and a > e:
        return ('applier cast beyond the plan (continuation after a mid-phase draw/return) [%s]' % bp, '1')
    if e is not None and e > a:
        return ('executor cast beyond the plan (executor-only extra action) [%s]' % bp, '1')
    sus = field(r, 'suspended')
    if sus:
        side = 'applier' if int(sus['apply']) > int(sus['exec']) else 'executor'
        return ('%s suspended a card the other did not' % side, '1')
    cd = field(r, 'cards_drawn')
    if cd and e is None:
        side = 'executor' if int(cd['exec']) > int(cd['apply']) else 'applier'
        return ('%s drew more with no cast difference (cycling / dig activations) [%s]' % (side, bp), '1')
    if hx and gy and set(d['f'] for d in fs) <= {'hand', 'graveyard', 'library', 'cards_drawn'}:
        return ('different card discarded / milled', '1')
    if r['bp_mask']:
        return ('breakpoint plan, both greedy, continuation differs', '1')
    return ('other: ' + '+'.join(d['f'] for d in fs[:3]), '?')

def main():
    path = sys.argv[1]
    nex = int(sys.argv[sys.argv.index('--examples') + 1]) if '--examples' in sys.argv else 1
    per = collections.defaultdict(lambda: collections.Counter())
    cls = collections.Counter()
    clsdeck = collections.defaultdict(collections.Counter)
    ex = {}
    for ln in open(path, errors='replace'):
        if not ln.startswith('{'):
            continue
        r = json.loads(ln)
        if r.get('status') != 'done':
            per[('status', r.get('status'))]['n'] += 1
            continue
        d = deck_of(r['job'])
        c = 'd0' if r['depth'] == 0 else 'srch'
        p = per[(d, c)]
        p['n'] += 1
        p['bp'] += 1 if r['bp_mask'] else 0
        p['pin'] += r['pinned']
        p['rs'] += 1 if (r['exec_solves'] or r['exec_bp_resolves'] or r['entries'] > 1) else 0
        p['apply_us'] += int(r['apply_ms'] * 1000)
        p['exec_us'] += int(r['exec_net_ms'] * 1000)
        if r['equal'] or r['both_won']:
            p['eq'] += 1
            continue
        k = classify(r)
        if k[0] == 'which identical copy (card number only)':
            p['eq_name'] += 1
        cls[(c,) + k] += 1
        clsdeck[(c,) + k][d] += 1
        ex.setdefault((c,) + k, []).append(r) if len(ex.get((c,) + k, [])) < nex else None
    print('== per deck (eq% = fingerprint-equal or both won; eqN% also folds identical-copy swaps)')
    print(f"{'deck':24s} {'cls':4s} {'phases':>7s} {'eq%':>6s} {'eqN%':>6s} {'bp%':>5s} {'pin%':>5s} {'rslv%':>6s} {'apply_ms':>9s} {'exec_net':>9s}")
    tot = collections.Counter()
    for (d, c), p in sorted(per.items(), key=lambda kv: (kv[0][1] or '', kv[0][0] or '')):
        if d == 'status':
            print('status', c, p['n']); continue
        n = p['n']
        tot.update({c + '_n': n, c + '_eq': p['eq'], c + '_eqn': p['eq'] + p['eq_name'], c + '_bp': p['bp'], c + '_rs': p['rs']})
        print(f"{d[:24]:24s} {c:4s} {n:7d} {100*p['eq']/n:6.1f} {100*(p['eq']+p['eq_name'])/n:6.1f} {100*p['bp']/n:5.1f} {100*p['pin']/n:5.1f} {100*p['rs']/n:6.1f} {p['apply_us']/n/1000:9.3f} {p['exec_us']/n/1000:9.3f}")
    for c in ('srch', 'd0'):
        n = tot[c + '_n'] or 1
        print(f"TOTAL {c}: phases={tot[c+'_n']} eq%={100*tot[c+'_eq']/n:.2f} eqN%={100*tot[c+'_eqn']/n:.2f} bp%={100*tot[c+'_bp']/n:.2f} reentry/resolve%={100*tot[c+'_rs']/n:.2f}")
    print('\n== difference classes (cls, class, kind): count, top decks')
    for k, v in sorted(cls.items(), key=lambda kv: (kv[0][0], -kv[1])):
        print(f"{v:6d}  [{k[0]}] kind {k[2]}  {k[1]}   decks: " + ', '.join(f'{d}={n}' for d, n in clsdeck[k].most_common(5)))
        for r in ex[k]:
            print(f"        e.g. {r['job']} gi={r['gi']} seed={r['seed']} T{r['turn']} {r['phase']} src={r['src']} plan: {r.get('plan','')[:150]}")
            for d in [d for d in r['diffs'] if d['f'] != 'attach'][:3]:
                print(f"             {d['f']}: exec+[{d['exec_only'][:110]}] apply+[{d['apply_only'][:110]}]")

if __name__ == '__main__':
    main()
