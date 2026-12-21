#!/usr/bin/env python3
"""K census of NC-K root decisions (side A = Enchanted Evening) from [nck-census] / [nc-k] stderr lines.

usage: analyze.py <manifest.json> <batch.err> [<out.wins dir>] [--examples N]

Aggregate (src/ai/NcK.h Aggregate/Better/Pick): per candidate over the K samples, (1) more samples with a win, (2) lower
sum of win turns (no win = maxt+1), (3) the exact-tie key (LandTieKey), (4) candidate index. Only candidates with in=1
(no absent sample and a playable line) enter.

Per scored decision with >= 2 entered candidates:
  class 'tiebreak'  winner and runner-up tie exactly on (1) and (2): the pick is the tie order, not the samples.
  class 'agg'       the samples decide.
  L1 / L2           the pick changes when some 1 (resp. 2) of the K samples is removed (Pick recomputed on the rest,
                    same tie keys). min_flip = smallest such m (1, 2, or >2).
  carried           the winner's lead over the runner-up rests on <= 2 samples: wins-tier lead dW in {1,2}; or equal wins
                    and the sum lead is gone once the 1-2 samples with the largest per-sample turn advantage are removed.
"""
import itertools, json, random, re, sys, collections, statistics
from pathlib import Path

args = [a for a in sys.argv[1:] if not a.startswith('--')]
nex = 6
if '--examples' in sys.argv:
    nex = int(sys.argv[sys.argv.index('--examples') + 1]); args = [a for a in args if a != str(nex)]
man, err = args[0], args[1]
wins_dir = args[2] if len(args) > 2 else None
jobs = json.load(open(man))['jobs']
seed2job = {j['seed']: j for j in jobs}
opp_of = lambda j: j['name'].split('__')[1]

cen_re = re.compile(r'^\[nck-census\] seed=(\d+) T(\d+) pre=(\d) K=(\d+) maxt=(\d+) pick=(-?\d+) landtie=(\d) own=([-\d,]+)(.*)$')
cand_re = re.compile(r'c(\d+) in=(\d) tie=(-?\d+|-) wt=([\w,]+) \{(.*)\}$')
sum_re = re.compile(r'^\[nc-k\] seed=(\d+) T(\d+) pre=(\d) K=(\d+) agree0=(\d+) proposed=(\d+) cands=(\d+) .*pick=(\d+) changed=(\d) ')


def agg(vals, ks, maxt):
    w = 0; s = 0
    for k in ks:
        v = vals[k]
        if v <= maxt: w += 1
        s += v
    return (w, s)


def better(a, b):
    return a[0] > b[0] or (a[0] == b[0] and a[1] < b[1])


def pick(C, ks, maxt):
    best = None; ba = None
    for i, c in enumerate(C):
        a = agg(c['v'], ks, maxt)
        if best is None or better(a, ba) or (not better(ba, a) and c['tie'] < C[best]['tie']):
            best, ba = i, a
    return best


def order(C, ks, maxt):
    """Candidates sorted best-first (Pick's order)."""
    def key(i):
        a = agg(C[i]['v'], ks, maxt)
        return (-a[0], a[1], C[i]['tie'], i)
    return sorted(range(len(C)), key=key)


decs = []
summ = []
_seen_lines = set()
for line in open(err, errors='replace'):
    m = sum_re.match(line)
    if m:
        seed = int(m.group(1))
        if seed in seed2job:
            summ.append(dict(seed=seed, T=int(m.group(2)), pre=int(m.group(3)), K=int(m.group(4)),
                             agree0=int(m.group(5)), proposed=int(m.group(6)), cands=int(m.group(7)),
                             changed=int(m.group(9))))
        continue
    m = cen_re.match(line)
    if not m: continue
    if '--dedupe' in sys.argv:
        if line in _seen_lines: continue
        _seen_lines.add(line)
    seed = int(m.group(1))
    if seed not in seed2job: continue   # side B (opponent seeds) or another job
    K, maxt, pk = int(m.group(4)), int(m.group(5)), int(m.group(6))
    own = [int(x) for x in m.group(8).split(',')]
    allc = []
    for part in m.group(9).split(' | ')[1:]:
        cm = cand_re.match(part.strip())
        assert cm, part
        vals = []
        for x in cm.group(4).split(','):
            vals.append(-1 if x == 'x' else maxt + 1 if x == 'nw' else int(x))
        allc.append(dict(idx=int(cm.group(1)), inn=cm.group(2) == '1',
                         tie=0 if cm.group(3) == '-' else int(cm.group(3)), v=vals, key=cm.group(5)))
    C = [c for c in allc if c['inn']]
    d = dict(seed=seed, job=seed2job[seed]['name'], opp=opp_of(seed2job[seed]), T=int(m.group(2)), pre=int(m.group(3)),
             K=K, maxt=maxt, pick=pk, own=own, all=allc, C=C, landtie=int(m.group(7)))
    ks = list(range(K))
    if len(C) >= 1:
        w = pick(C, ks, maxt)
        d['repro'] = (C[w]['idx'] == pk)
        d['w'] = w
    decs.append(d)

ok = sum(1 for d in decs if d.get('repro')); tot = sum(1 for d in decs if 'repro' in d)
print(f'decisions with a census line (side A): {len(decs)}; Pick reproduced {ok}/{tot}')

_cards = json.load(open('/workspaces/MagicDeckTester/.claude/worktrees/duel-kcensus/src/cards/data/cards.json'))
_lands = set()
for _c in (list(_cards.values())[0] if len(_cards) == 1 else _cards.values()):
    if isinstance(_c, dict) and 'Land' in (_c.get('types') or []): _lands.add(_c['name'])


def sig(key):
    """MATERIAL signature of a root key: the sorted non-land cards it casts/activates (land choice, fetch, order and
    targets ignored). Two candidates with one signature are the same play for the 'derailment' question."""
    if key == '<pass>': return ()
    names = []
    for part in key.split(' + ')[1:]:
        nm = re.sub(r'^\d+:', '', part)
        nm = re.sub(r'\(x\d+\)', '', nm)
        nm = re.split(r'[@>]', nm)[0].strip()
        nm = re.sub(r' (u?lkeep\d+)$', '', nm)
        if nm and nm not in _lands: names.append(nm)
    return tuple(sorted(names))


for d in decs:
    C, K, maxt = d['C'], d['K'], d['maxt']
    ks = list(range(K))
    if len(C) < 2:
        d['cls'] = 'single'; continue
    o = order(C, ks, maxt)
    w = o[0]
    for c in C: c['sig'] = sig(c['key'])
    others = [i for i in o[1:] if C[i]['sig'] != C[w]['sig']]   # materially different alternatives, best first
    d['n_mat'] = len(others) + 1
    if not others:
        d['cls'] = 'immaterial'; continue      # every entered candidate is the same play (land/order/target variants)
    r = others[0]
    aw, ar = agg(C[w]['v'], ks, maxt), agg(C[r]['v'], ks, maxt)
    d['r'] = r; d['aw'] = aw; d['ar'] = ar
    d['dW'] = aw[0] - ar[0]; d['dT'] = (ar[1] - aw[1]) / K
    d['cls'] = 'tiebreak' if (aw == ar) else 'agg'
    flips = {}
    for m_ in (1, 2):
        n = 0; tot_ = 0
        for S_ in itertools.combinations(ks, m_):
            rest = [k for k in ks if k not in S_]
            tot_ += 1
            p_ = pick(C, rest, maxt)
            if C[p_]['sig'] != C[w]['sig']: n += 1       # the pick moves to a MATERIALLY different play
        flips[m_] = (n, tot_)
    d['flips'] = flips
    d['min_flip'] = 1 if flips[1][0] else 2 if flips[2][0] else 3
    # BOOTSTRAP STABILITY: resample n of the K samples with replacement (the K samples standing in for the population of
    # hidden-information worlds); share of resamples whose pick is materially the same play. n = 8, 12, 16 as a rough
    # plug-in for "what if K had been n" (it cannot see worlds the 8 samples missed, so it flatters larger n).
    rng = random.Random(d['seed'] * 1000 + d['T'] * 2 + d['pre'])
    d['boot'] = {}
    for n_ in (8, 12, 16):
        same = 0
        for _ in range(400):
            ks_ = [rng.randrange(K) for _ in range(n_)]
            if C[pick(C, ks_, maxt)]['sig'] == C[w]['sig']: same += 1
        d['boot'][n_] = same / 400.0
    vw, vr = C[w]['v'], C[r]['v']
    a_only = [k for k in ks if vw[k] <= maxt < vr[k]]     # winner wins, material runner-up does not
    b_only = [k for k in ks if vr[k] <= maxt < vw[k]]
    d['a_only'], d['b_only'] = a_only, b_only
    # DERAILMENT SHAPE: the runner-up is at least as fast as the winner on every sample where both win, strictly
    # faster on at least one, and loses only on the 1-2 samples (a_only) that hand the winner its lead.
    both = [k for k in ks if vw[k] <= maxt and vr[k] <= maxt]
    d['derail'] = (d['cls'] == 'agg' and 1 <= len(a_only) <= 2 and not b_only and d['dW'] > 0
                   and all(vr[k] <= vw[k] for k in both) and any(vr[k] < vw[k] for k in both))
    # How "doomed" is each a_only sample: share of the OTHER entered candidates with no win there.
    d['a_only_doom'] = [sum(1 for i, c in enumerate(C) if i != w and c['v'][k] > maxt) / (len(C) - 1) for k in a_only]
    if d['cls'] == 'agg':
        if d['dW'] > 0:
            d['carried'] = d['dW'] <= 2
            d['tier'] = 'wins'
        else:
            diffs = sorted((vr[k] - vw[k] for k in ks), reverse=True)   # >0 = winner sooner
            lead = sum(diffs)
            d['carried'] = (lead - diffs[0] <= 0) or (lead - diffs[0] - diffs[1] <= 0)
            d['tier'] = 'turns'
    d['nw_all'] = all(v > maxt for c in C for v in c['v'])

S = [d for d in decs if d['cls'] in ('agg', 'tiebreak')]
A = [d for d in decs if d['cls'] == 'agg']
print(f"side-A NC-K summary lines: {len(summ)}  (unanimous, no scoring: {sum(1 for s in summ if s['proposed']==1)};"
      f" scored: {sum(1 for s in summ if s['proposed']>1)}; changed vs sample 0: {sum(s['changed'] for s in summ)})")
print(f"scored decisions with a census line: {len(decs)}  single entered candidate: {sum(1 for d in decs if d['cls']=='single')}"
      f"  all entered candidates the same play (land/order/target variants only): {sum(1 for d in decs if d['cls']=='immaterial')}"
      f"  >=2 entered: {len(S)} (decided by the samples: {len(A)}; exact tie, tie order decides: {len(S)-len(A)})")
print(f"  of the tie-order decisions, every candidate no-win on every sample: {sum(1 for d in S if d['cls']=='tiebreak' and d['nw_all'])}")


def rate(D, f):
    n = sum(1 for d in D if f(d)); return f'{n}/{len(D)} ({100.0*n/len(D):.0f}%)' if D else '0/0'


def block(title, D):
    print(f'\n== {title}: {len(D)} sample-decided decisions')
    if not D: return
    print('  leave-1-out flips (some single sample removed -> different pick):', rate(D, lambda d: d['min_flip'] == 1))
    print('  leave-2-out flips (some pair removed, no single):              ', rate(D, lambda d: d['min_flip'] == 2))
    print('  flip at <= 2 removed:                                           ', rate(D, lambda d: d['min_flip'] <= 2))
    print('  carried by <= 2 samples (winner lead rests on 1-2 samples):    ', rate(D, lambda d: d.get('carried')))
    print('  DERAILMENT shape (runner-up >= as fast wherever both win, loses only on the 1-2 samples that decide):',
          rate(D, lambda d: d['derail']))
    dd = [x for d in D if d['derail'] for x in d['a_only_doom']]
    if dd: print(f'    on those deciding samples, share of other candidates that also fail: mean {statistics.mean(dd):.2f}')
    print('  RAZOR-THIN lead (same samples won and total win-turn lead of 1 turn over K samples):',
          rate(D, lambda d: d['dW'] == 0 and round(d['dT'] * d['K']) <= 1))
    print('  one-sample WIN lead (dW=1):', rate(D, lambda d: d['dW'] == 1),
          ' either:', rate(D, lambda d: d['dW'] == 1 or (d['dW'] == 0 and round(d['dT'] * d['K']) <= 1)))
    print('  lead in the WINS tier:', rate(D, lambda d: d['tier'] == 'wins'),
          ' dW=1:', rate(D, lambda d: d['dW'] == 1), ' dW=2:', rate(D, lambda d: d['dW'] == 2))
    for n_ in (8, 12, 16):
        b = [d['boot'][n_] for d in D]
        print(f'  bootstrap n={n_:2d}: mean P(same play) {statistics.mean(b):.3f}; decisions with P < 0.8: '
              f'{sum(1 for x in b if x < 0.8)}/{len(b)}; P < 0.6: {sum(1 for x in b if x < 0.6)}/{len(b)}')
    fr1 = [d['flips'][1][0] / d['flips'][1][1] for d in D]
    print(f'  mean share of single-sample removals that flip: {statistics.mean(fr1):.3f}')
    print(f"  candidates entered: mean {statistics.mean(len(d['C']) for d in D):.2f}, max {max(len(d['C']) for d in D)}")


block('ALL', A)
for opp in sorted({d['opp'] for d in A}):
    block(opp, [d for d in A if d['opp'] == opp])
print('\n== by turn (sample-decided): T: n, flip<=2, carried')
byT = collections.defaultdict(list)
for d in A: byT[d['T']].append(d)
for T in sorted(byT):
    D = byT[T]
    print(f"  T{T:<2} n={len(D):3d}  flip<=2 {rate(D, lambda d: d['min_flip']<=2):>14}  carried {rate(D, lambda d: d.get('carried')):>14}"
          f"  L1 {rate(D, lambda d: d['min_flip']==1):>14}")

# NOISE FLOOR: two entered candidates that are the SAME play (one material signature: they differ only in the land,
# fetch, order or targets) are scored on the same K worlds. How often does one win a world the other does not? That is
# an upper bound on the evaluation's own win/no-win noise (land variants can differ for real). Compared with pairs of
# materially different plays.
same_d = same_n = diff_d = diff_n = strict_d = strict_n = 0
def land_of(key):
    m = re.match(r'land=([^>/+]*)', key)
    return m.group(1).strip() if m else ''

for d in decs:
    C, K, maxt = d['C'], d['K'], d['maxt']
    if len(C) < 2: continue
    for c in C: c.setdefault('sig', sig(c['key']))
    for i in range(len(C)):
        for j in range(i + 1, len(C)):
            dis = sum(1 for k in range(K) if (C[i]['v'][k] <= maxt) != (C[j]['v'][k] <= maxt))
            if C[i]['sig'] == C[j]['sig']:
                same_d += dis; same_n += K
                if land_of(C[i]['key']) == land_of(C[j]['key']): strict_d += dis; strict_n += K
            else: diff_d += dis; diff_n += K
if same_n and diff_n:
    print(f"\n== win/no-win disagreement per (pair, sample): same play {same_d}/{same_n} = {same_d/same_n:.3f};"
          f" materially different plays {diff_d}/{diff_n} = {diff_d/diff_n:.3f}")
    if strict_n: print(f"   same play AND same land card (order / fetch notation / Aura target only): {strict_d}/{strict_n} = {strict_d/strict_n:.3f}")

duel_re = re.compile(r'^\[duel\] job=(\S+) .*winner=(\S+) round=(\d+) .*a_cpu_ms=(\d+) b_cpu_ms=(\d+)')
rows = []
for line in open(err, errors='replace'):
    m = duel_re.match(line)
    if m and m.group(1) in {j['name'] for j in jobs}:
        rows.append((m.group(1).split('__')[1], int(m.group(4)), int(m.group(5)), m.group(2), int(m.group(3))))
if rows:
    print('\n== per-game CPU (side A / side B), from [duel] lines')
    for opp in sorted({r[0] for r in rows}) + [None]:
        R_ = [r for r in rows if opp is None or r[0] == opp]
        print(f"  {opp or 'ALL':10} n={len(R_):2d} A-cpu mean {statistics.mean(r[1] for r in R_)/1000:7.1f}s  "
              f"B-cpu {statistics.mean(r[2] for r in R_)/1000:7.1f}s  EE wins {sum(1 for r in R_ if r[3] == 'A')}"
              f"  mean round {statistics.mean(r[4] for r in R_):.1f}")

print('\n== examples (sample-decided, flip at 1 removal), per-sample win turns (nw = no win)')
ex = [d for d in A if d['min_flip'] == 1 and d['derail']] + [d for d in A if d['min_flip'] == 1 and not d['derail']]
seen = collections.Counter()
for d in ex:
    if seen[d['opp']] >= max(1, nex // 4 + 1): continue
    seen[d['opp']] += 1
    C, K, maxt = d['C'], d['K'], d['maxt']
    print(f"\n  {d['job']} T{d['T']} {'main1' if d['pre'] else 'main2'}  K={K}  entered={len(C)} distinct plays={d['n_mat']} derail={d['derail']}  dW={d['dW']} "
          f"dTurn/sample={d['dT']:+.2f}  L1 flips {d['flips'][1][0]}/{d['flips'][1][1]}  L2 {d['flips'][2][0]}/{d['flips'][2][1]}")
    o = order(C, list(range(K)), maxt)
    shown = []; sigs = set()
    for i in o:
        if C[i]['sig'] in sigs: continue
        sigs.add(C[i]['sig']); shown.append(i)
    for rank, i in enumerate(shown[:4]):
        c = C[i]
        vs = ' '.join('nw' if v > maxt else str(v) for v in c['v'])
        a = agg(c['v'], range(K), maxt)
        print(f"    {'WIN ' if rank == 0 else '    '}wins={a[0]} mean={a[1]/K:5.2f} tie={c['tie']} [{vs}]  {c['key'][:110]}")

json.dump([{k: v for k, v in d.items() if k not in ('all',)} for d in decs], open(Path(err).with_suffix('.census.json'), 'w'),
          default=str)
