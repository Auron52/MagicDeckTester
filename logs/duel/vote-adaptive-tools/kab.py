#!/usr/bin/env python3
"""K 8/12/16 A/B (build/scratch/duel/int/kab, READ-ONLY): EE (side A) runs K = 8/12/16, the opponent K = 8.
Per K: finished games, EE wins, EE CPU per game and per NC-K decision, stage-2 units per decision, vote/agree rates;
paired by deal (opponent + index) so the cost ratio is over the same deals."""
import re, collections, statistics as st, glob, os
B = '/workspaces/MagicDeckTester/build/scratch/duel/int/kab/'
games = {}
seedA = {}
nk = collections.defaultdict(list)
for l in open(B + 'batch.err', errors='replace'):
    if l.startswith('[duel] job='):
        d = dict(re.findall(r'(\w+)=(\S+)', l))
        games[d['job']] = d; seedA[d['job']] = d['a_seed']
    elif l.startswith('[nc-k] seed='):
        d = dict(re.findall(r'(\w+)=(\S+)', l)); d['T'] = int(re.search(r' T(\d+) ', l).group(1))
        nk[d['job']].append(d)
wins = {}
for f in glob.glob(B + 'logs/*.wins'):
    j = os.path.basename(f)[:-5]
    t = open(f).read().split()
    wins[j] = t
def k_of(j): return int(j.split('__')[0][3:])
def deal(j): return '__'.join(j.split('__')[1:])
per = collections.defaultdict(dict)
for j, g in games.items():
    K = k_of(j)
    dec = [d for d in nk[j] if d['seed'] == g['a_seed']]
    # last attempt only
    cut = 0
    for i in range(1, len(dec)):
        if dec[i]['T'] < dec[i - 1]['T']: cut = i
    dec = dec[cut:]
    per[deal(j)][K] = dict(winner=g['winner'], round=int(g['round']), a_cpu=int(g['a_cpu_ms']) / 1000,
                           ndec=len(dec), units=[int(d['extra_units']) for d in dec],
                           votes=sum(1 for d in dec if int(d['cands']) > 1),
                           agree_all=sum(1 for d in dec if d['agree0'] == d['K']),
                           rounds=sum(1 for d in dec if int(d['rounds']) > 0))
for K in (8, 12, 16):
    rows = [v[K] for v in per.values() if K in v]
    nd = sum(r['ndec'] for r in rows)
    u = [x for r in rows for x in r['units']]
    print(f"K={K}: games {len(rows)}, EE wins {sum(r['winner']=='A' for r in rows)} ({100*sum(r['winner']=='A' for r in rows)/max(1,len(rows)):.1f}%), "
          f"decisions {nd}, votes {sum(r['votes'] for r in rows)} ({100*sum(r['votes'] for r in rows)/max(1,nd):.0f}%), "
          f"all-agree {100*sum(r['agree_all'] for r in rows)/max(1,nd):.0f}%, with rounds {100*sum(r['rounds'] for r in rows)/max(1,nd):.0f}%, "
          f"stage-2 units/decision mean {st.mean(u)/1e3:.0f}k median {st.median(u)/1e3:.0f}k, "
          f"EE CPU/game mean {st.mean(r['a_cpu'] for r in rows):.0f}s, EE CPU/decision {sum(r['a_cpu'] for r in rows)/max(1,nd):.1f}s")
# paired by deal (all three K finished)
both = [d for d, v in per.items() if all(K in v for K in (8, 12, 16))]
print('paired deals (all three K):', len(both))
for K in (12, 16):
    r_cpu = sum(per[d][K]['a_cpu'] for d in both) / sum(per[d][8]['a_cpu'] for d in both)
    r_dec = (sum(per[d][K]['a_cpu'] for d in both) / sum(per[d][K]['ndec'] for d in both)) / (sum(per[d][8]['a_cpu'] for d in both) / sum(per[d][8]['ndec'] for d in both))
    r_u = (sum(sum(per[d][K]['units']) for d in both) / sum(per[d][K]['ndec'] for d in both)) / (sum(sum(per[d][8]['units']) for d in both) / sum(per[d][8]['ndec'] for d in both))
    w8 = sum(per[d][8]['winner'] == 'A' for d in both); wK = sum(per[d][K]['winner'] == 'A' for d in both)
    flips = sum((per[d][8]['winner'] == 'A') != (per[d][K]['winner'] == 'A') for d in both)
    print(f'  K={K} vs 8 on {len(both)} paired deals: EE CPU/game x{r_cpu:.2f}, EE CPU/decision x{r_dec:.2f}, stage-2 units/decision x{r_u:.2f}; '
          f'EE wins {w8} -> {wK} ({flips} deals change winner)')
by_opp = collections.defaultdict(lambda: collections.Counter())
for d in both:
    o = d.split('__')[0]
    for K in (8, 12, 16): by_opp[o][K] += per[d][K]['winner'] == 'A'
    by_opp[o]['n'] += 1
for o, c in sorted(by_opp.items()): print(f"  vs {o}: n={c['n']} EE wins K8 {c[8]} K12 {c[12]} K16 {c[16]}")
